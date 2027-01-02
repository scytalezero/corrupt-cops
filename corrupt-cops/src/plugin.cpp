// Corrupt Cops (.asi) for GTA VI: ViceHook, with its own page in the Kerosene menu.
// Phase 1: police ignore crimes against criminal-owned places, and non-lethal brawls.
// Classification, attribution and the state machine live in locations.cpp and policy.cpp.
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "natives.h"
#include "kerosene_addon.h"
#include "locations.h"
#include "policy.h"
#include "json.h"
#include "survey.h"
#include "presence.h"
#include "lock.h"

#define MOD_ID "corruptcops.main"
#define MOD_NAME "Corrupt Cops"
#define MOD_VERSION "0.3.7"

static HMODULE g_module;
static std::atomic<const KeroseneApiV1*> g_kerosene{nullptr};
// Threading: Kerosene callbacks and the HUD draw run on the UI fiber. scriptMain runs on the
// script fiber. Only the script fiber calls natives, loads g_db, or mutates g_policy.
// UI callbacks copy settings under g_lock and set atomic request flags. The script tick
// consumes those flags at the top. unloadHandlerRegister runs on the script thread, so the
// unload handler may restore directly. Shutdown sets the restore flag; the next script tick
// restores if the loop is still alive, and unload covers Insert reload.
static std::mutex g_lock;
static Settings g_settings;
static LocationDb g_db;
static Policy g_policy;
static bool g_loadedLocations;
static bool g_weBlocked;
static bool g_firstEnableTold;
static std::atomic<bool> g_effectsOff{false};
static std::atomic<bool> g_reqRestore{false};
static std::atomic<bool> g_reqReload{false};
static std::atomic<bool> g_reqNotice{false};
static std::atomic<bool> g_reqSurveyLog{false};
static std::atomic<bool> g_reqSurveyTeleport{false};
static std::atomic<bool> g_missionFlag{false};
static std::atomic<int> g_cachedStars{0};
static std::vector<uint64_t> g_lawHashes, g_civilianHashes, g_guardHashes;
static Entity g_tracked[16];
static int g_trackedN;
static int g_dispatchHandle;
static int g_incidentOff;
static char g_statusLocation[128] = "Unknown";
static char g_statusImmunity[128] = "Off";
static KeroItem g_rowEnabled, g_rowHideouts, g_rowBusiness, g_rowBrawls, g_rowGangAnywhere;
static KeroItem g_rowSpill, g_rowGrace, g_rowStrict, g_rowFeedback, g_rowDebug, g_rowSurvey, g_rowPresence;
static KeroHud g_hud;
static char g_statusSurvey[128] = "Off";
static char g_statusGangAnywhere[32] = "On";
static SurveySample g_lastSurvey;
static SurveySample g_lastLoggedSurvey;
static uint32_t g_lastSurveyReadMs;
static uint32_t g_lastSurveyLogMs;
static int g_surveyCycle;
enum class TeleportPhase { Idle, WaitGround, WaitStill };
static TeleportPhase g_teleportPhase = TeleportPhase::Idle;
static SurveyTeleportTarget g_teleportTarget;
static uint32_t g_teleportWaitStartMs;
static uint32_t g_stillStartMs;
static float g_stillX, g_stillY, g_stillZ;
static bool g_stillArmed;
static float g_lastPlayerX, g_lastPlayerY, g_lastPlayerZ;
static bool g_havePlayerPos;
static uint64_t g_staleRobbery, g_staleInterior;
static bool g_haveStaleKeys;
static int g_lastWantedLog = -1;
static uint32_t g_wantedSeq = 0;

static void resetSurveyTeleport();

static void logBoth(const char* text) {
    logLine(text);
    const KeroseneApiV1* k = g_kerosene.load();
    if (k && KEROSENE_API_HAS(k, log) && k->log) k->log(k->context, 0, text);
}

static void releasePolice() {
    Ped me = PLAYER::PLAYER_PED_ID();
    if (g_weBlocked && me.valid()) {
        MISC::VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(me, FALSE);
        g_weBlocked = false;
    }
    if (g_incidentOff) {
        _UNNAMED::VI_SET_WANTED_INCIDENT_DISPATCH_ENABLED(g_incidentOff, TRUE);
        g_incidentOff = 0;
    }
    if (g_dispatchHandle) {
        MISC::REMOVE_DISPATCH_SPAWN_BLOCKING_AREA(g_dispatchHandle);
        g_dispatchHandle = 0;
    }
}

static void restorePolice() {
    releasePolice();
    g_policy.reset();
    g_trackedN = 0;
    resetSurveyTeleport();
    presenceReset();
    lockReset();
}

static void logWantedChange(int stars, uint32_t nowMs) {
    if (g_lastWantedLog >= 0 && stars != g_lastWantedLog) {
        char buf[128];
        snprintf(buf, sizeof buf, "[CorruptCops] wanted from=%d to=%d t=%u seq=%u", g_lastWantedLog, stars, nowMs,
                 ++g_wantedSeq);
        logBoth(buf);
    }
    g_lastWantedLog = stars;
}

static void logStarsBlocked(const char* reason) {
    char buf[160];
    snprintf(buf, sizeof buf, "[CorruptCops] stars-blocked reason=%s", reason);
    logBoth(buf);
}

static void notePlayerJump(float x, float y, float z) {
    if (g_havePlayerPos) {
        const float dx = x - g_lastPlayerX, dy = y - g_lastPlayerY, dz = z - g_lastPlayerZ;
        if (dx * dx + dy * dy + dz * dz > 200.f * 200.f) {
            g_policy.clearLearnedPending();
            presenceOnJump();
            lockOnJump();
            Ped me = PLAYER::PLAYER_PED_ID();
            g_staleRobbery = me.valid() ? _UNNAMED::VI_GET_ROBBERY_LOCATION_OF_PED(me, TRUE) : 0;
            g_staleInterior = 0;
            if (me.valid()) {
                const int interiorId = INTERIOR::GET_INTERIOR_FROM_ENTITY(me);
                if (interiorId) {
                    alignas(16) float pos[4] = {};
                    alignas(16) uint32_t nameBuf[4] = {};
                    INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(interiorId, reinterpret_cast<Any>(pos),
                                                                reinterpret_cast<Any>(nameBuf));
                    g_staleInterior = nameBuf[0];
                }
            }
            g_haveStaleKeys = g_staleRobbery || g_staleInterior;
            logBoth("[CorruptCops] jump cleared pending presence and learned keys");
        }
    }
    g_lastPlayerX = x;
    g_lastPlayerY = y;
    g_lastPlayerZ = z;
    g_havePlayerPos = true;
}

static void setSurveyStatus(const char* text) {
    std::lock_guard<std::mutex> lock(g_lock);
    snprintf(g_statusSurvey, sizeof g_statusSurvey, "%s", text);
}

static void emitSurveyLine(const SurveySample& s) {
    char line[560];
    char buf[600];
    formatSurveyLine(line, sizeof line, s);
    snprintf(buf, sizeof buf, "[CorruptCops] %s", line);
    logBoth(buf);
    g_lastLoggedSurvey = s;
}

static void resetSurveyTeleport() {
    g_teleportPhase = TeleportPhase::Idle;
    g_stillArmed = false;
}

static void logSurveyPeds();
static bool pedCopNative(Ped ped);
static bool tryReadCopNative(Ped ped, bool& isCop);

static void tickSurvey(const Settings& settings, uint32_t nowMs) {
    const bool force = g_reqSurveyLog.exchange(false);
    if (!settings.survey) {
        if (force) setSurveyStatus("Survey mode is off");
        return;
    }
    if (g_teleportPhase != TeleportPhase::Idle && !force) return;

    const bool due = g_lastSurveyReadMs == 0 || nowMs - g_lastSurveyReadMs >= 3000u;
    if (!force && !due) return;

    SurveySample sample = readSurveySample(g_db);
    g_lastSurveyReadMs = nowMs;
    if (!sample.valid) return;
    g_lastSurvey = sample;

    if (force) {
        emitSurveyLine(sample);
        g_lastSurveyLogMs = nowMs;
        logSurveyPeds();
        setSurveyStatus("Logged this spot");
        return;
    }
    if (!settings.survey) return;
    if (!surveySampleChanged(g_lastLoggedSurvey, sample)) return;
    if (g_lastSurveyLogMs != 0 && nowMs - g_lastSurveyLogMs < 3000u) return;
    emitSurveyLine(sample);
    g_lastSurveyLogMs = nowMs;
    logSurveyPeds();
}

static void logSurveyPeds() {
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return;
    Vector3 p = ENTITY::GET_ENTITY_COORDS(me, FALSE);
    Entity nearPeds[8];
    const int n = worldGetNear(VH_WORLD_PEDS, &p, 40.f, nearPeds, 8);
    int logged = 0;
    for (int i = 0; i < n && i < 8 && logged < 8; i++) {
        Ped ped = nearPeds[i];
        if (!ped.valid() || ped == me || !ENTITY::DOES_ENTITY_EXIST(ped)) continue;
        const uint64_t rel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
        const uint64_t model = ENTITY::GET_ENTITY_MODEL(ped);
        const uint64_t faction = static_cast<uint64_t>(static_cast<uint32_t>(ENTITY::VI_GET_ENTITY_FACTION(ped)));
        bool isCop = false;
        const bool copOk = tryReadCopNative(ped, isCop);
        const int copNative = !copOk ? -1 : (isCop ? 1 : 0);
        // Survey fields for the loot check. Policy uses the same knocked and dead reads.
        const int knocked = PED::WAS_PED_KNOCKED_OUT(ped) ? 1 : 0;
        const int dead = (PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || ENTITY::IS_ENTITY_DEAD(ped)) ? 1 : 0;
        char buf[360];
        snprintf(buf, sizeof buf,
                 "[CorruptCops] survey-ped i=%d pedtype=none copnative=%d rel=0x%llx model=0x%llx faction=0x%llx knocked=%d dead=%d",
                 logged, copNative, static_cast<unsigned long long>(rel), static_cast<unsigned long long>(model),
                 static_cast<unsigned long long>(faction), knocked, dead);
        logBoth(buf);
        logged++;
    }
}

static const char* teleportBlockText(SurveyTeleportBlock why) {
    switch (why) {
        case SurveyTeleportBlock::SurveyOff: return "Survey mode is off";
        case SurveyTeleportBlock::NoLocations: return "No locations file";
        case SurveyTeleportBlock::MissingCentre: return "Spot-check centre missing";
        case SurveyTeleportBlock::Mission: return "Survey teleport skipped: mission or cutscene";
        case SurveyTeleportBlock::Vehicle: return "Leave the vehicle before survey teleport";
        case SurveyTeleportBlock::NoPlayer: return "No player to teleport";
        case SurveyTeleportBlock::Wanted: return "Survey teleport skipped: player is wanted";
        default: return "";
    }
}

static void tickSurveyTeleport(const Settings& settings, uint32_t nowMs) {
    if (g_reqSurveyTeleport.exchange(false)) {
        const SurveyTeleportBlock why = surveyTeleportBlockReason(settings.survey, g_db.loaded, g_missionFlag.load());
        if (why != SurveyTeleportBlock::None) {
            const char* text = teleportBlockText(why);
            setSurveyStatus(text);
            char buf[192];
            snprintf(buf, sizeof buf, "[CorruptCops] %s", text);
            logBoth(buf);
        } else if (!nextSurveySpot(g_db, g_surveyCycle, g_teleportTarget)) {
            setSurveyStatus("Spot-check centre missing");
            logBoth("[CorruptCops] Spot-check centre missing");
        } else {
            Ped me = PLAYER::PLAYER_PED_ID();
            Vector3 dest{g_teleportTarget.x, g_teleportTarget.y, g_teleportTarget.z};
            ENTITY::SET_ENTITY_COORDS(me, dest, FALSE, FALSE, FALSE, FALSE, -1.f);
            g_teleportPhase = TeleportPhase::WaitGround;
            g_teleportWaitStartMs = nowMs;
            g_stillArmed = false;
            char buf[192];
            snprintf(buf, sizeof buf, "[CorruptCops] survey teleport to %s", g_teleportTarget.id);
            logBoth(buf);
            setSurveyStatus(buf + 14);
        }
    }

    if (g_teleportPhase == TeleportPhase::Idle) return;
    if (!settings.survey) {
        resetSurveyTeleport();
        return;
    }
    const SurveyTeleportBlock why = surveyTeleportBlockReason(true, g_db.loaded, g_missionFlag.load());
    if (why == SurveyTeleportBlock::Mission || why == SurveyTeleportBlock::Vehicle || why == SurveyTeleportBlock::NoPlayer ||
        why == SurveyTeleportBlock::Wanted) {
        resetSurveyTeleport();
        setSurveyStatus(teleportBlockText(why));
        return;
    }

    Ped me = PLAYER::PLAYER_PED_ID();
    if (g_teleportPhase == TeleportPhase::WaitGround) {
        Vector3 here{g_teleportTarget.x, g_teleportTarget.y, g_teleportTarget.z};
        const bool loaded = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me) == TRUE ||
                            ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION(here) == TRUE;
        if (!loaded && nowMs - g_teleportWaitStartMs < 5000u) return;
        float groundZ = g_teleportTarget.z;
        if (probeStreetGround(g_teleportTarget.x, g_teleportTarget.y, g_teleportTarget.z, groundZ)) {
            Vector3 dest{g_teleportTarget.x, g_teleportTarget.y, groundZ};
            ENTITY::SET_ENTITY_COORDS(me, dest, FALSE, FALSE, FALSE, FALSE, -1.f);
        }
        g_teleportPhase = TeleportPhase::WaitStill;
        g_stillArmed = false;
        return;
    }

    if (g_teleportPhase == TeleportPhase::WaitStill) {
        Vector3 p = ENTITY::GET_ENTITY_COORDS(me, FALSE);
        if (!g_stillArmed) {
            g_stillX = p.x;
            g_stillY = p.y;
            g_stillZ = p.z;
            g_stillStartMs = nowMs;
            g_stillArmed = true;
            return;
        }
        const float dx = p.x - g_stillX, dy = p.y - g_stillY, dz = p.z - g_stillZ;
        if (dx * dx + dy * dy + dz * dz > 0.25f) {
            g_stillX = p.x;
            g_stillY = p.y;
            g_stillZ = p.z;
            g_stillStartMs = nowMs;
            return;
        }
        if (nowMs - g_stillStartMs < 3000u) return;
        SurveySample sample = readSurveySample(g_db);
        if (sample.valid) {
            emitSurveyLine(sample);
            g_lastSurvey = sample;
            g_lastSurveyLogMs = nowMs;
            g_lastSurveyReadMs = nowMs;
        }
        resetSurveyTeleport();
        setSurveyStatus("Logged after survey teleport");
        logBoth("[CorruptCops] Logged after survey teleport");
    }
}

static std::string moduleDir() {
    char path[MAX_PATH] = "";
    GetModuleFileNameA(g_module, path, MAX_PATH);
    char* slash = std::strrchr(path, '\\');
    if (!slash) slash = std::strrchr(path, '/');
    if (slash) slash[1] = 0;
    return path;
}

static void loadLocations() {
    g_loadedLocations = true;
    std::vector<std::string> paths;
    const KeroseneApiV1* k = g_kerosene.load();
    if (k && KEROSENE_API_HAS(k, get_data_dir) && k->get_data_dir) {
        char dir[MAX_PATH] = "";
        if (k->get_data_dir(k->context, dir, sizeof dir) == 0 && dir[0]) {
            std::string base = dir;
            if (base.back() != '\\' && base.back() != '/') base += '\\';
            paths.push_back(base + "locations.json");
        }
    }
    paths.push_back(moduleDir() + "locations.json");
    paths.push_back(moduleDir() + "data\\locations.json");
    g_db = LocationDb{};
    for (const std::string& path : paths) {
        LocationDb got = loadLocationsFile(path);
        if (got.loaded) {
            g_db = std::move(got);
            break;
        }
        if (g_db.log.empty()) g_db = std::move(got);
    }
    for (const std::string& line : g_db.log) {
        char buf[256];
        snprintf(buf, sizeof buf, "[CorruptCops] %s", line.c_str());
        logBoth(buf);
    }
    if (!g_db.loaded) logBoth("[CorruptCops] no locations file; staying vanilla");

    g_lawHashes.clear();
    g_civilianHashes.clear();
    g_guardHashes.clear();
    for (const std::string& path : paths) {
        std::string roles = path;
        const size_t slash = roles.find_last_of("\\/");
        if (slash != std::string::npos) roles = roles.substr(0, slash + 1) + "roles.json";
        bool ok = false;
        std::string text;
        {
            FILE* f = fopen(roles.c_str(), "rb");
            if (!f) continue;
            char buf[512];
            size_t n;
            while ((n = fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
            fclose(f);
            ok = true;
        }
        if (!ok) continue;
        Json root;
        std::string err;
        if (!parseJson(text, root, err) || !root.isObj()) continue;
        auto take = [](const Json* v, std::vector<uint64_t>& out) {
            if (!v || !v->isArr()) return;
            for (const Json& item : v->a) {
                if (item.isStr()) out.push_back(std::strtoull(item.s.c_str(), nullptr, 0));
                else if (item.isNum()) out.push_back(static_cast<uint64_t>(item.n));
            }
        };
        take(root.get("law"), g_lawHashes);
        take(root.get("civilian"), g_civilianHashes);
        take(root.get("guard"), g_guardHashes);
        break;
    }
}

static uint64_t pedFaction(Ped ped) {
    // Decision path. The presence probe uses the same faction-then-relationship read
    // and does not skip or zero a dead ped.
    const int faction = ENTITY::VI_GET_ENTITY_FACTION(ped);
    if (faction) return static_cast<uint64_t>(static_cast<uint32_t>(faction));
    return PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
}

static bool listedHash(const std::vector<uint64_t>& list, uint64_t hash) {
    if (!hash) return false;
    for (uint64_t h : list)
        if (h == hash) return true;
    return false;
}

// This build has no GET_PED_TYPE and no documented ped-type enum.
// 0xCC532654BF7AE433 is unnamed here; the hash database calls it _IS_PED_A_COP
// (openrage exe-ghidra-consensus). A true answer is treated as law. A false
// answer is not treated as civilian.
static bool tryReadCopNative(Ped ped, bool& isCop) {
    isCop = false;
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    // A ped with no model cannot be queried. Treat that as unreadable.
    if (!ENTITY::GET_ENTITY_MODEL(ped)) return false;
    isCop = _UNNAMED::_0xCC532654BF7AE433(ped) == TRUE;
    return true;
}

static bool pedCopNative(Ped ped) {
    bool isCop = false;
    return tryReadCopNative(ped, isCop) && isCop;
}

static void fillCopNative(Crime& c, Ped ped) {
    c.copNativeOk = tryReadCopNative(ped, c.copNative);
    // Bryan 2027-01-02 18:03: an unreadable cop native is not a whole-victim
    // unreadability. Policy treats that victim as not a cop unless the role is law.
}

static Role classifyRole(uint64_t faction) {
    // Unsurveyed hashes stay Unknown. Unknown is never treated as a civilian for immunity.
    if (listedHash(g_lawHashes, faction)) return Role::Cop;
    if (listedHash(g_guardHashes, faction)) return Role::GuardNpc;
    if (listedHash(g_civilianHashes, faction)) return Role::Civilian;
    if (faction == 0xe884f9b9 || faction == 0x2836dad) return Role::Civilian;
    return Role::Unknown;
}

static Role classifyPed(Ped ped) {
    const uint64_t faction = pedFaction(ped);
    const uint64_t rel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
    if (pedCopNative(ped)) return Role::Cop;
    if (listedHash(g_lawHashes, faction) || listedHash(g_lawHashes, rel)) return Role::Cop;
    const Role fromFaction = classifyRole(faction);
    const Role fromRel = classifyRole(rel);
    if (fromFaction == Role::Cop || fromRel == Role::Cop) return Role::Cop;
    if (fromFaction == Role::GuardNpc || fromRel == Role::GuardNpc) return Role::GuardNpc;
    if (fromFaction == Role::Civilian || fromRel == Role::Civilian) {
        if ((fromFaction == Role::Civilian || fromFaction == Role::Unknown) &&
            (fromRel == Role::Civilian || fromRel == Role::Unknown))
            return Role::Civilian;
    }
    return Role::Unknown;
}

// Community joaat of the group names. Not surveyed in this game yet.
static constexpr uint32_t kGroupUnarmed = 0xa00fc1e4;
static constexpr uint32_t kGroupMelee = 0xd49321d4;
static constexpr uint32_t kGroupPistol = 0x18d5fa97;
static constexpr uint32_t kGroupSmg = 0xc6e9a5c5;
static constexpr uint32_t kGroupRifle = 0x39d5c192;
static constexpr uint32_t kGroupMg = 0x451b04bc;
static constexpr uint32_t kGroupShotgun = 0x33431399;
static constexpr uint32_t kGroupSniper = 0xb7bbd827;
static constexpr uint32_t kGroupHeavy = 0xa27a4f9f;
static constexpr uint32_t kGroupStungun = 0x29268262;
static constexpr uint32_t kGroupThrown = 0x5c4c5883;

static bool firearmGroup(uint32_t group) {
    return group == kGroupPistol || group == kGroupSmg || group == kGroupRifle || group == kGroupMg ||
           group == kGroupShotgun || group == kGroupSniper || group == kGroupHeavy || group == kGroupStungun;
}

static Attack currentAttack(Ped me) {
    alignas(16) uint32_t weaponBuf[4] = {};
    WEAPON::GET_CURRENT_PED_WEAPON(me, reinterpret_cast<Any>(weaponBuf), 0, FALSE);
    const Hash weapon = weaponBuf[0];
    if (PED::IS_PED_SHOOTING(me)) return Attack::Gun;
    // Bryan 2027-01-02: classify by weapon group. Unarmed is its own group.
    // Bryan 18:02: an unreadable or unknown group is treated as a brawl attack.
    const uint32_t group = weapon ? WEAPON::GET_WEAPONTYPE_GROUP(weapon) : kGroupUnarmed;
    if (!weapon || weapon == 0x5595784F || group == kGroupUnarmed) {
        if (PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) && !PED::IS_PED_IN_MELEE_COMBAT(me)) return Attack::Vehicle;
        return Attack::Unarmed;
    }
    if (!group) return Attack::Unknown;
    if (group == kGroupMelee) return Attack::MeleeWeapon;
    if (firearmGroup(group)) return Attack::Gun;
    if (group == kGroupThrown) return Attack::Other;
    if (PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) && !PED::IS_PED_IN_MELEE_COMBAT(me)) return Attack::Vehicle;
    return Attack::Unknown;
}

static void fillPlace(Crime& c, Ped who) {
    c.robbery = _UNNAMED::VI_GET_ROBBERY_LOCATION_OF_PED(who, TRUE);
    if (g_haveStaleKeys && c.robbery && c.robbery == g_staleRobbery) c.robbery = 0;
    const int interior = INTERIOR::GET_INTERIOR_FROM_ENTITY(who);
    if (interior) {
        alignas(16) float pos[4] = {};
        alignas(16) uint32_t nameBuf[4] = {};
        INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(interior, reinterpret_cast<Any>(pos), reinterpret_cast<Any>(nameBuf));
        c.interior = nameBuf[0];
        c.room = INTERIOR::GET_ROOM_KEY_FROM_ENTITY(who);
        c.roomKnown = c.room != 0;
    }
    Vector3 p = ENTITY::GET_ENTITY_COORDS(who, FALSE);
    c.x = p.x;
    c.y = p.y;
    c.z = p.z;
}

static World readWorld() {
    World w;
    Ped me = PLAYER::PLAYER_PED_ID();
    w.stars = me.valid() ? PLAYER::GET_PLAYER_WANTED_LEVEL(me) : 0;
    w.nowMs = static_cast<uint32_t>(MISC::GET_GAME_TIMER());
    Vector3 p = me.valid() ? ENTITY::GET_ENTITY_COORDS(me, FALSE) : Vector3{};
    w.playerX = p.x;
    w.playerY = p.y;
    w.playerZ = p.z;
    w.playerDead = !me.valid() || PLAYER::IS_PLAYER_DEAD(PLAYER::GET_PLAYER_INDEX()) || PED::IS_PED_DEAD_OR_DYING(me, TRUE);

    VhFlow flow{};
    const BOOL flowOk = getFlowState(&flow);
    w.authoredReadable = flowOk == TRUE;
    w.mission = flowOk && !flow.ticking;
    w.randomEvent = AUDIO::VI_IS_CUTSCENE_ACTIVE() == TRUE;
    // Fakegame exposes a scripted random event as a running script hash 0xC0FFEE00.
    if (SCRIPT::DOES_SCRIPT_WITH_NAME_HASH_EXIST(0xC0FFEE00)) w.randomEvent = true;

    const int incident = _UNNAMED::VI_GET_WANTED_INCIDENT_BY_PLAYER(me, 0, FALSE);
    if (incident > 0) {
        Vector3 ic = _UNNAMED::VI_GET_WANTED_INCIDENT_COORDS(incident, FALSE);
        if (ic.x == 0 && ic.y == 0 && ic.z == 0) w.incidentCoordsOk = false;
    }

    if (!me.valid()) return w;
    const Attack attack = currentAttack(me);
    Entity nearPeds[32];
    const int n = worldGetNear(VH_WORLD_PEDS, &p, 80.f, nearPeds, 32);
    for (int i = 0; i < n && i < 32; i++) {
        Ped ped = nearPeds[i];
        if (!ped.valid() || ped == me) continue;
        Crime c;
        c.kind = TargetKind::Ped;
        c.pedId = static_cast<int>(ped.a & 0x7fffffff);
        c.attack = attack;
        const bool exists = ENTITY::DOES_ENTITY_EXIST(ped);
        if (!exists) {
            c.vanished = true;
            c.identified = true;
            w.crimes.push_back(c);
            continue;
        }
        const bool damaged = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(ped, me, TRUE, TRUE);
        if (!damaged) {
            // Refresh a victim we already track, without adding bystanders.
            for (int t = 0; t < g_trackedN; t++) {
                if (!(g_tracked[t] == ped)) continue;
                Crime keep;
                keep.identified = true;
                keep.kind = TargetKind::Ped;
                keep.pedId = static_cast<int>(ped.a & 0x7fffffff);
                keep.attack = attack;
                keep.freshAttack = false;
                keep.inCombat = PED::IS_PED_IN_COMBAT(ped, me) || PED::IS_PED_IN_COMBAT(me, ped);
                fillPlace(keep, ped);
                keep.faction = pedFaction(ped);
                keep.role = classifyPed(ped);
                for (const Location& loc : g_db.rows)
                    if (listedHolder(loc, keep.faction)) keep.role = Role::Holder;
                keep.dead = PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || ENTITY::IS_ENTITY_DEAD(ped);
                fillCopNative(keep, ped);
                w.crimes.push_back(keep);
            }
            continue;
        }
        c.identified = true;
        fillPlace(c, ped);
        c.faction = pedFaction(ped);
        c.role = classifyPed(ped);
        for (const Location& loc : g_db.rows)
            if (listedHolder(loc, c.faction)) c.role = Role::Holder;
        if (c.robbery) {
            const Location* place = findByRobbery(g_db, c.robbery);
            if (place && (place->klass == "public" || place->id.find("cache") != std::string::npos)) c.looseCache = place->id.find("cache") != std::string::npos;
            if (place && place->klass == "public" && place->id.find("garage") != std::string::npos) c.playerProperty = true;
        }
        c.dead = PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || PED::IS_PED_FATALLY_INJURED(ped) || ENTITY::IS_ENTITY_DEAD(ped);
        c.inCombat = PED::IS_PED_IN_COMBAT(ped, me) || PED::IS_PED_IN_COMBAT(me, ped);
        c.unreadable = false;
        fillCopNative(c, ped);
        w.crimes.push_back(c);
        ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(ped);
        bool seen = false;
        for (int t = 0; t < g_trackedN; t++)
            if (g_tracked[t] == ped) seen = true;
        if (!seen && g_trackedN < 16) g_tracked[g_trackedN++] = ped;
    }
    // Refresh tracked victims that are no longer in the nearby list, and drop ended ones.
    int kept = 0;
    for (int t = 0; t < g_trackedN; t++) {
        Ped ped = g_tracked[t];
        if (!ENTITY::DOES_ENTITY_EXIST(ped)) {
            Crime gone;
            gone.identified = true;
            gone.kind = TargetKind::Ped;
            gone.pedId = static_cast<int>(ped.a & 0x7fffffff);
            gone.vanished = true;
            gone.role = Role::Unknown;
            w.crimes.push_back(gone);
            continue;
        }
        if (PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || ENTITY::IS_ENTITY_DEAD(ped)) {
            Crime dead;
            dead.identified = true;
            dead.kind = TargetKind::Ped;
            dead.pedId = static_cast<int>(ped.a & 0x7fffffff);
            dead.dead = true;
            dead.attack = attack;
            dead.faction = pedFaction(ped);
            dead.role = classifyPed(ped);
            fillPlace(dead, ped);
            fillCopNative(dead, ped);
            w.crimes.push_back(dead);
            continue;
        }
        g_tracked[kept++] = ped;
    }
    g_trackedN = kept;

    // Body loot. _FIND_ENTITY_LOOTING_PED is listing-guess and the return type
    // disagrees across tables, so a miss does not prove there is no loot.
    // Bryan 18:02: if the state cannot be read, allow the loot on a non-cop.
    {
        Ped looted = ENTITY::_FIND_ENTITY_LOOTING_PED(me);
        if (looted.valid() && ENTITY::DOES_ENTITY_EXIST(looted)) {
            Crime c;
            c.identified = true;
            c.loot = true;
            c.kind = TargetKind::Ped;
            c.pedId = static_cast<int>(looted.a & 0x7fffffff);
            fillPlace(c, looted);
            c.faction = pedFaction(looted);
            c.role = classifyPed(looted);
            fillCopNative(c, looted);
            // A ped with no model cannot be queried, same as the cop native.
            const bool stateOk = ENTITY::GET_ENTITY_MODEL(looted) != 0;
            c.stateReadable = stateOk;
            c.dead = stateOk && (PED::IS_PED_DEAD_OR_DYING(looted, TRUE) || ENTITY::IS_ENTITY_DEAD(looted));
            c.knockedOut = stateOk && PED::WAS_PED_KNOCKED_OUT(looted);
            w.crimes.push_back(c);
        }
    }

    if (_UNNAMED::VI_DOES_PED_HAVE_ROBBER_COMPONENT(me)) {
        Crime theft;
        theft.identified = true;
        theft.kind = TargetKind::Place;
        theft.theft = true;
        theft.role = Role::Unknown;
        fillPlace(theft, me);
        w.crimes.push_back(theft);
    }
    // Standing in a robbery location is not a crime. A place crime needs a robbed or alarmed target.
    Hash robbery = _UNNAMED::VI_GET_ROBBERY_LOCATION_OF_PED(me, TRUE);
    if (robbery && (STREAMING::VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE(robbery) || _UNNAMED::VI_DOES_PED_HAVE_ROBBER_COMPONENT(me))) {
        Crime c;
        c.identified = true;
        c.kind = TargetKind::Place;
        fillPlace(c, me);
        c.robbery = robbery;
            if (g_haveStaleKeys && robbery && robbery == g_staleRobbery) {
            robbery = 0;
            c.robbery = 0;
        } else if (g_haveStaleKeys && robbery && robbery != g_staleRobbery) {
            g_haveStaleKeys = false;
        }
        const Location* loc = findByRobbery(g_db, robbery);
        // A live interior can identify the Place when the robbery hash is missing or not a live key.
        if (!loc && c.interior) loc = findByInterior(g_db, c.interior, c.room, c.roomKnown);
        // Session 5: unknown Place keys inside verified non-front criminal bounds identify the Place.
        if (!loc) {
            bool tie = false;
            loc = findUnknownPlaceBounds(g_db, c.robbery, c.interior, c.x, c.y, c.z, true, tie);
            if (tie) loc = nullptr;
        }
        c.role = (loc && !loc->faction.empty()) ? Role::Holder : Role::Unknown;
        if (loc && loc->id.find("cache") != std::string::npos) c.looseCache = true;
        if (loc && loc->klass == "public") c.playerProperty = loc->id.find("garage") != std::string::npos || loc->id.find("safehouse") != std::string::npos;
        if (!loc) c.identified = false;
        w.crimes.push_back(c);
    }

    Entity nearCars[16];
    const int nv = worldGetNear(VH_WORLD_VEHICLES, &p, 80.f, nearCars, 16);
    for (int i = 0; i < nv && i < 16; i++) {
        Vehicle car = nearCars[i];
        if (!car.valid() || !ENTITY::DOES_ENTITY_EXIST(car)) continue;
        if (!ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(car, me, TRUE, TRUE)) continue;
        Crime c;
        c.identified = true;
        c.kind = TargetKind::Vehicle;
        c.vehicleId = ENTITY::GET_ENTITY_MODEL(car);
        c.attack = Attack::Vehicle;
        fillPlace(c, car);
        w.crimes.push_back(c);
        ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(car);
    }
    return w;
}

// Returns false when this decision stood down because a wanted block was already set by someone else.
static bool applyDecision(const Decision& d, const World& w) {
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) {
        restorePolice();
        return true;
    }
    if (d.holdSuppression) {
        if (!g_weBlocked) {
            const BOOL already = _UNNAMED::VI_IS_WANTED_LEVEL_BLOCKED(me);
            if (already) {
                // Someone else owns the block. Leave it alone and treat the case as uncertain.
                bool debug = false;
                {
                    std::lock_guard<std::mutex> lock(g_lock);
                    debug = g_settings.debug;
                }
                if (debug) logBoth("[CorruptCops] debug wanted block already set by someone else; standing down");
                return false;
            }
            MISC::VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(me, TRUE);
            g_weBlocked = true;  // only when we set the block
            logStarsBlocked("held");
        }
        const int now = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
        if (now > w.stars && g_policy.starsBefore() == 0) {
            PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me);
            logStarsBlocked("cleared");
        }
        // Never raise stars. Never clear when stars_before > 0.
    } else if (g_weBlocked || g_dispatchHandle || g_incidentOff) {
        // Release the block, but keep grace and tracking. A full reset here would
        // forget the last hostile act and grant spillover immunity again next tick.
        releasePolice();
    }
    return true;
}

static uint32_t g_lastNoticeMs = 0;
static uint32_t g_lastPhoneMs = 0;
static bool g_noticeCooling = false;
static bool g_phoneCooling = false;

static bool feedbackCooling(int feedback, uint32_t nowMs) {
    if (feedback == 2) return g_phoneCooling && nowMs - g_lastPhoneMs < 60000u;
    return g_noticeCooling && nowMs - g_lastNoticeMs < 60000u;
}

static void markFeedbackShown(int feedback, uint32_t nowMs) {
    if (feedback == 2) {
        g_lastPhoneMs = nowMs;
        g_phoneCooling = true;
    } else {
        g_lastNoticeMs = nowMs;
        g_noticeCooling = true;
    }
}

static void showLockNotice(uint32_t nowMs) {
    if (!lockNoticePending()) return;
    int feedback = 0;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        feedback = g_settings.feedback;
    }
    if (feedback == 0) {
        markLockNoticeShown();
        return;
    }
    if (feedbackCooling(feedback, nowMs)) return;
    const char* line = "Gang territory: cops won't respond";
    const KeroseneApiV1* k = g_kerosene.load();
    if (feedback == 2) {
        if (hudTextCard("Precinct (Do Not Save)", "Heard shots on gang turf. Anyway, lunch.", 0, 6.f, 0)) {
            markFeedbackShown(feedback, nowMs);
            markLockNoticeShown();
            return;
        }
    }
    if (k && k->abi_major == KEROSENE_ADDON_ABI_MAJOR && k->abi_minor >= 4 && KEROSENE_API_HAS(k, game_show) && k->game_show) {
        if (k->game_show(k->context, KEROSENE_GAME_NOTICE, line, nullptr) == KEROSENE_OK) {
            markFeedbackShown(feedback, nowMs);
            markLockNoticeShown();
            return;
        }
    }
    if (k && k->notify) k->notify(k->context, line);
    else showNotification(line);
    markFeedbackShown(feedback, nowMs);
    markLockNoticeShown();
}

static void showFeedback(const Decision& d, uint32_t nowMs) {
    if (!d.immune || !g_policy.encounterNotice()) return;
    g_policy.markNoticeShown();
    int feedback = 0;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        feedback = g_settings.feedback;
    }
    if (feedback == 0) return;
    if (feedbackCooling(feedback, nowMs)) return;
    const char* line = "No units dispatched. This address isn't on the payroll.";
    if (g_policy.noticeKind() && std::strcmp(g_policy.noticeKind(), "lock") == 0)
        line = "Gang territory: cops won't respond";
    else if (g_policy.noticeKind() && std::strcmp(g_policy.noticeKind(), "brawl") == 0)
        line = "No units dispatched. This address isn't on the payroll.";
    else if (g_policy.noticeKind() && std::strcmp(g_policy.noticeKind(), "gang") == 0)
        line = "No units dispatched. This address isn't on the payroll.";
    const KeroseneApiV1* k = g_kerosene.load();
    if (feedback == 2) {
        if (hudTextCard("Precinct (Do Not Save)", "Heard shots at the old stash house. Anyway, lunch.", 0, 6.f, 0)) {
            markFeedbackShown(feedback, nowMs);
            return;
        }
    }
    if (k && k->abi_major == KEROSENE_ADDON_ABI_MAJOR && k->abi_minor >= 4 && KEROSENE_API_HAS(k, game_show) && k->game_show) {
        if (k->game_show(k->context, KEROSENE_GAME_NOTICE, line, nullptr) == KEROSENE_OK) {
            markFeedbackShown(feedback, nowMs);
            return;
        }
    }
    if (k && k->notify) k->notify(k->context, line);
    else showNotification(line);
    markFeedbackShown(feedback, nowMs);
}

static void KEROSENE_CALL drawDebug(void*, const KeroHudFrameV1* frame) {
    const KeroseneApiV1* k = g_kerosene.load();
    if (!k || !frame) return;
    char line[160];
    char immunity[128];
    {
        std::lock_guard<std::mutex> lock(g_lock);
        snprintf(line, sizeof line, "%s", g_statusLocation);
        snprintf(immunity, sizeof immunity, "%s", g_statusImmunity);
    }
    k->draw_text(k->context, 8, 8, line, 16, 0xFFFFFFFF, 0);
    k->draw_text(k->context, 8, 28, immunity, 16, 0xFFFFFFFF, 0);
    snprintf(line, sizeof line, "stars %d", g_cachedStars.load());
    k->draw_text(k->context, 8, 48, line, 16, 0xFFFFFFFF, 0);
}

static void tickMod() {
    if (g_reqReload.exchange(false)) {
        g_loadedLocations = false;
    }
    if (!g_loadedLocations) loadLocations();
    if (g_reqRestore.exchange(false) || g_effectsOff.load()) {
        restorePolice();
        if (g_effectsOff.load()) return;
    }
    if (g_reqNotice.exchange(false)) {
        const char* line = "Corrupt Cops: the cops only protect who pays them. Criminal turf doesn't pay.";
        const KeroseneApiV1* k = g_kerosene.load();
        if (k && k->notify) k->notify(k->context, line);
        else showNotification(line);
    }
    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        settings = g_settings;
    }
    const uint32_t nowMs = static_cast<uint32_t>(MISC::GET_GAME_TIMER());
    // Master switch off: skip the nearby crime scan. Survey and teleport stay cheap
    // and run on their own 3 s cadence or on a menu/hotkey request.
    if (!settings.enabled) {
        if (g_weBlocked || g_dispatchHandle || g_incidentOff) restorePolice();
        g_policy.reset();
        {
            std::lock_guard<std::mutex> lock(g_lock);
            snprintf(g_statusLocation, sizeof g_statusLocation, "%s", "Unknown");
            snprintf(g_statusImmunity, sizeof g_statusImmunity, "%s", "Off");
        }
        tickSurveyTeleport(settings, nowMs);
        tickSurvey(settings, nowMs);
        {
            Ped meOff = PLAYER::PLAYER_PED_ID();
            const int starsOff = meOff.valid() ? PLAYER::GET_PLAYER_WANTED_LEVEL(meOff) : 0;
            logWantedChange(starsOff, nowMs);
        }
        tickPresence(settings, g_db, nowMs, false, g_lawHashes);
        const KeroseneApiV1* kOff = g_kerosene.load();
        if (kOff && g_hud && KEROSENE_API_HAS(kOff, hud_set_visible)) kOff->hud_set_visible(kOff->context, g_hud, settings.debug ? 1 : 0);
        return;
    }
    {
        Ped jumpPed = PLAYER::PLAYER_PED_ID();
        Vector3 jumpPos = jumpPed.valid() ? ENTITY::GET_ENTITY_COORDS(jumpPed, FALSE) : Vector3{};
        notePlayerJump(jumpPos.x, jumpPos.y, jumpPos.z);
    }
    World w = readWorld();
    if (g_missionFlag.load()) w.mission = true;
    tickLocks(settings, g_db, w.nowMs, g_lawHashes);
    w.inLock = playerInLock(w.playerX, w.playerY, w.playerZ, w.lockId);
    g_cachedStars.store(w.stars);
    // Attribution: if stars rose and we cannot name the crime, mark attribution failed.
    static int lastStars = 0;
    if (w.stars > lastStars && w.crimes.empty()) w.attributionOk = false;
    lastStars = w.stars;

    Decision d = g_policy.tick(w, settings, g_db);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        snprintf(g_statusLocation, sizeof g_statusLocation, "%s", g_policy.statusLocation().c_str());
        snprintf(g_statusImmunity, sizeof g_statusImmunity, "%s", g_policy.statusImmunity().c_str());
    }
    if (settings.debug) {
        static std::string lastDebug;
        static uint32_t lastDebugMs = 0;
        std::string joined;
        for (const std::string& line : g_policy.debugLines()) joined += line + "\n";
        const uint32_t now = w.nowMs;
        if (joined != lastDebug && (lastDebugMs == 0 || now - lastDebugMs >= 1000u)) {
            lastDebug = joined;
            lastDebugMs = now;
            for (const std::string& line : g_policy.debugLines()) {
                char buf[560];
                snprintf(buf, sizeof buf, "[CorruptCops] %s", line.c_str());
                logBoth(buf);
            }
        }
    }
    for (const std::string& line : g_policy.learnedLines()) {
        char buf[240];
        snprintf(buf, sizeof buf, "[CorruptCops] %s", line.c_str());
        logBoth(buf);
    }
    if (applyDecision(d, w)) {
        showFeedback(d, w.nowMs);
        showLockNotice(w.nowMs);
        if (d.immune && w.inLock) {
            // Crime blocked inside a lock uses the same notice path and cooldown.
            Decision lockNotice = d;
            lockNotice.immune = true;
            (void)lockNotice;
        }
    }
    static bool wasTracking = false;
    const bool tracking = g_policy.trackingAny();
    if (wasTracking && !tracking) g_trackedN = 0;
    wasTracking = tracking;
    tickSurveyTeleport(settings, w.nowMs);
    tickSurvey(settings, w.nowMs);
    static int s_presenceStars = -1;
    static bool s_presenceCrime = false;
    const bool starEvent = s_presenceStars >= 0 && w.stars != s_presenceStars;
    s_presenceStars = w.stars;
    const bool crimeNow = !w.crimes.empty();
    const bool crimeEvent = crimeNow && !s_presenceCrime;
    s_presenceCrime = crimeNow;
    tickPresence(settings, g_db, w.nowMs, starEvent || crimeEvent, g_lawHashes);
    logWantedChange(w.stars, w.nowMs);
    const KeroseneApiV1* k = g_kerosene.load();
    if (k && g_hud && KEROSENE_API_HAS(k, hud_set_visible)) k->hud_set_visible(k->context, g_hud, settings.debug ? 1 : 0);
}

static void KEROSENE_CALL onEnabled(void*, int32_t v) {
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_settings.enabled = v != 0;
    }
    if (v) {
        g_effectsOff.store(false);
        g_reqReload.store(true);
        if (!g_firstEnableTold) {
            g_firstEnableTold = true;
            g_reqNotice.store(true);
        }
    } else {
        g_reqRestore.store(true);
    }
}
static void KEROSENE_CALL onHideouts(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.hideouts = v != 0; }
static void KEROSENE_CALL onBusiness(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.businesses = v != 0; }
static void KEROSENE_CALL onBrawls(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.brawls = v != 0; }
static void KEROSENE_CALL onGangAnywhere(void*, int32_t v) {
    std::lock_guard<std::mutex> lock(g_lock);
    g_settings.gangAnywhere = v != 0;
    snprintf(g_statusGangAnywhere, sizeof g_statusGangAnywhere, "%s", v ? "On" : "Off");
}
static void KEROSENE_CALL onSpill(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.spilloverM = v; }
static void KEROSENE_CALL onGrace(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.graceS = v; }
static void KEROSENE_CALL onStrict(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.strictness = static_cast<Strictness>(v); }
static void KEROSENE_CALL onFeedback(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.feedback = v; }
static void KEROSENE_CALL onDebug(void*, int32_t v) { std::lock_guard<std::mutex> lock(g_lock); g_settings.debug = v != 0; }
static void KEROSENE_CALL onPresence(void*, int32_t v) {
    std::lock_guard<std::mutex> lock(g_lock);
    g_settings.presenceLog = v != 0;
}
static void KEROSENE_CALL onSurvey(void*, int32_t v) {
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_settings.survey = v != 0;
        snprintf(g_statusSurvey, sizeof g_statusSurvey, "%s", v ? "On" : "Off");
    }
    if (v) g_reqReload.store(true);
}
static void KEROSENE_CALL onLogSpot(void*) { g_reqSurveyLog.store(true); }
static void KEROSENE_CALL onSurveyTeleport(void*) { g_reqSurveyTeleport.store(true); }
static void KEROSENE_CALL onSurveyHotkey(void*, KeroHotkey, uint32_t event) {
    if (event == KEROSENE_HOTKEY_DOWN) g_reqSurveyLog.store(true);
}
static void KEROSENE_CALL onReset(void*) {
    const KeroseneApiV1* k = g_kerosene.load();
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_settings = Settings{};
        snprintf(g_statusGangAnywhere, sizeof g_statusGangAnywhere, "On");
    }
    if (!k) return;
    if (g_rowEnabled) k->item_set_toggle(k->context, g_rowEnabled, 0);
    if (g_rowHideouts) k->item_set_toggle(k->context, g_rowHideouts, 1);
    if (g_rowBusiness) k->item_set_toggle(k->context, g_rowBusiness, 1);
    if (g_rowBrawls) k->item_set_toggle(k->context, g_rowBrawls, 1);
    if (g_rowGangAnywhere) k->item_set_toggle(k->context, g_rowGangAnywhere, 1);
    if (g_rowGangAnywhere) k->item_set_toggle(k->context, g_rowGangAnywhere, 1);
    if (g_rowSpill) k->item_set_int(k->context, g_rowSpill, 40);
    if (g_rowGrace) k->item_set_int(k->context, g_rowGrace, 10);
    if (g_rowStrict) k->item_set_list(k->context, g_rowStrict, 1);
    if (g_rowFeedback) k->item_set_list(k->context, g_rowFeedback, 1);
    if (g_rowDebug) k->item_set_toggle(k->context, g_rowDebug, 0);
    if (g_rowSurvey) k->item_set_toggle(k->context, g_rowSurvey, 0);
    if (g_rowPresence) k->item_set_toggle(k->context, g_rowPresence, 1);
    g_reqRestore.store(true);
}
static void KEROSENE_CALL textSurvey(void*, char* out, uint32_t cap) {
    std::lock_guard<std::mutex> lock(g_lock);
    snprintf(out, cap, "%s", g_statusSurvey);
}
static void KEROSENE_CALL textLocation(void*, char* out, uint32_t cap) {
    std::lock_guard<std::mutex> lock(g_lock);
    snprintf(out, cap, "%s", g_statusLocation);
}
static void KEROSENE_CALL textImmunity(void*, char* out, uint32_t cap) {
    std::lock_guard<std::mutex> lock(g_lock);
    snprintf(out, cap, "%s", g_statusImmunity);
}
static void KEROSENE_CALL textGangAnywhere(void*, char* out, uint32_t cap) {
    std::lock_guard<std::mutex> lock(g_lock);
    snprintf(out, cap, "%s", g_statusGangAnywhere);
}

static void KEROSENE_CALL onEvent(void*, const KeroEventV1* e) {
    if (!e) return;
    if (e->type == KEROSENE_EVENT_EFFECTS_OFF) {
        g_effectsOff.store(true);
        g_reqRestore.store(true);
        g_reqSurveyLog.store(false);
        g_reqSurveyTeleport.store(false);
    } else if (e->type == KEROSENE_EVENT_PLAYER_DIED) {
        g_reqRestore.store(true);
    } else if (e->type == KEROSENE_EVENT_MISSION_STARTED) {
        g_missionFlag.store(true);
        g_reqRestore.store(true);
    } else if (e->type == KEROSENE_EVENT_MISSION_ENDED) {
        g_missionFlag.store(false);
    }
}

static void buildMenu(const KeroseneApiV1* api) {
    void* c = api->context;
    const KeroMenu page = api->menu_create(c, MOD_NAME);
    g_rowEnabled = api->add_toggle(c, page, "Corrupt Cops enabled", "Off: police stay vanilla. On: stars only for a confirmed cop, a known legit shop, or a mission.", 0, onEnabled, nullptr);
    api->item_set_saved(c, g_rowEnabled, 1);
    g_rowHideouts = api->add_toggle(c, page, "Gang hideouts", "Kept for saved settings. With the master switch on, hideout crimes are already immune unless a cop or legit key is involved.", 1, onHideouts, nullptr);
    api->item_set_saved(c, g_rowHideouts, 1);
    g_rowBusiness = api->add_toggle(c, page, "Criminal businesses", "Kept for saved settings. With the master switch on, these crimes are already immune unless a cop or legit key is involved.", 1, onBusiness, nullptr);
    api->item_set_saved(c, g_rowBusiness, 1);
    g_rowBrawls = api->add_toggle(c, page, "Brawls don't draw stars", "Kept for saved settings. Civilian fights, kills and loot are already immune unless the victim is a confirmed cop.", 1, onBrawls, nullptr);
    api->item_set_saved(c, g_rowBrawls, 1);
    g_rowGangAnywhere = api->add_toggle(c, page, "Gang members anywhere", "Kept for saved settings. Listed gang members are labelled; stars still need a cop or legit key.", 1, onGangAnywhere, nullptr);
    api->item_set_saved(c, g_rowGangAnywhere, 1);
    g_rowSpill = api->add_int(c, page, "Spillover radius", "Kept for saved settings. Spillover no longer decides stars under the inverted default.", 40, 0, 150, 5, "%d m", onSpill, nullptr);
    api->item_set_saved(c, g_rowSpill, 1);
    g_rowGrace = api->add_int(c, page, "Spillover grace time", "Kept for saved settings. Grace no longer decides stars under the inverted default.", 10, 0, 60, 1, "%d s", onGrace, nullptr);
    api->item_set_saved(c, g_rowGrace, 1);
    static const char* strictOpts[] = {"Strict", "Normal", "Loose"};
    g_rowStrict = api->add_list(c, page, "Strictness", "Kept for saved settings. Strictness no longer decides stars under the inverted default.", strictOpts, 3, 1, onStrict, nullptr);
    api->item_set_saved(c, g_rowStrict, 1);
    static const char* feedOpts[] = {"Off", "Notice", "Phone"};
    g_rowFeedback = api->add_list(c, page, "Feedback", "How the mod tells you the cops aren't coming.", feedOpts, 3, 1, onFeedback, nullptr);
    api->item_set_saved(c, g_rowFeedback, 1);
    g_rowDebug = api->add_toggle(c, page, "Debug overlay", "Show the current location, its class, the reason and immunity.", 0, onDebug, nullptr);
    api->item_set_saved(c, g_rowDebug, 1);
    g_rowSurvey = api->add_toggle(c, page, "Survey mode", "Read-only log of coords, interior, room and nearest robbery. Works with the master switch off.", 0, onSurvey, nullptr);
    api->item_set_saved(c, g_rowSurvey, 1);
    g_rowPresence = api->add_toggle(c, page, "Presence log", "Read-only nearby human counts. Animals are left out. Logs only while Debug overlay is on.", 1, onPresence, nullptr);
    api->item_set_saved(c, g_rowPresence, 1);
    api->add_action(c, page, "Log this spot", "Write one survey line now. Survey mode must be on.", onLogSpot, nullptr);
    api->add_action(c, page, "Teleport to next spot-check place", "Move to the next stored spot-check centre. Survey mode must be on. Leaves police alone.", onSurveyTeleport, nullptr);
    api->add_action(c, page, "Reset to defaults", "Put every Corrupt Cops setting back to its default.", onReset, nullptr);
    api->add_header(c, page, "Status");
    api->add_info(c, page, "Current location", "Where the last classified crime was.", textLocation, nullptr);
    api->add_info(c, page, "Immunity", "Whether the last crime was ignored.", textImmunity, nullptr);
    api->add_info(c, page, "Gang anywhere", "Whether listed gang members are ignored away from their sites.", textGangAnywhere, nullptr);
    api->add_info(c, page, "Survey", "Last survey or teleport status.", textSurvey, nullptr);
    if (KEROSENE_API_HAS(api, register_hotkey)) {
        KeroHotkeyDescV1 k = {sizeof k};
        k.id = "survey-log";
        k.name = "Log survey spot";
        k.description = "Write one survey line of coords, interior, room and nearest robbery.";
        k.key = 'U';
        k.callback = onSurveyHotkey;
        const KeroHotkey surveyHotkey = api->register_hotkey(c, &k);
        if (surveyHotkey && KEROSENE_API_HAS(api, add_hotkey_row)) api->add_hotkey_row(c, page, surveyHotkey);
    }

    if (KEROSENE_API_HAS(api, subscribe)) {
        api->subscribe(c, KEROSENE_EVENT_EFFECTS_OFF, onEvent, nullptr);
        api->subscribe(c, KEROSENE_EVENT_PLAYER_DIED, onEvent, nullptr);
        api->subscribe(c, KEROSENE_EVENT_MISSION_STARTED, onEvent, nullptr);
        api->subscribe(c, KEROSENE_EVENT_MISSION_ENDED, onEvent, nullptr);
    }
    if (KEROSENE_API_HAS(api, hud_create)) {
        KeroHudDescV1 d = {sizeof d};
        d.id = "corruptcops.debug";
        d.name = "Corrupt Cops debug";
        d.width = 360;
        d.height = 80;
        d.redraw_hz = 5;
        d.flags = KEROSENE_HUD_OFF_BY_DEFAULT;
        d.draw = drawDebug;
        g_hud = api->hud_create(c, &d);
        if (g_hud) api->hud_set_visible(c, g_hud, 0);
    }
}

KEROSENE_ADDON_MANIFEST(MOD_ID, MOD_NAME, MOD_VERSION, 3);

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 3;
    snprintf(out->id, sizeof out->id, "%s", MOD_ID);
    snprintf(out->name, sizeof out->name, "%s", MOD_NAME);
    snprintf(out->version, sizeof out->version, "%s", MOD_VERSION);
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR || !KEROSENE_API_HAS(api, add_info)) return KEROSENE_UNSUPPORTED_ABI;
    g_kerosene.store(api);
    presenceSetLogger(logBoth);
    lockSetLogger(logBoth);
    buildMenu(api);
    logBoth("[CorruptCops] page made in the Kerosene menu");
    return KEROSENE_OK;
}

KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {
    g_reqRestore.store(true);
    g_kerosene.store(nullptr);
}
}

static void onSelectViceHook(int, int item, int, void*) {
    bool enabled = false;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        enabled = g_settings.enabled;
    }
    if (item == 0) onEnabled(nullptr, enabled ? 0 : 1);
}

static void scriptMain() {
    const int page = menuPageAdd(g_module, MOD_NAME);
    VhMenuItem row{sizeof(VhMenuItem)};
    row.kind = VH_ITEM_ACTION;
    row.label = "Corrupt Cops enabled";
    row.callback = onSelectViceHook;
    menuItemAdd(page, &row);
    logLine("[CorruptCops] loaded");
    loadLocations();
    for (;;) {
        tickMod();
        WAIT(0);
    }
}

static void onUnload() {
    // SDK: the unload handler runs on the script thread, so natives are allowed here.
    g_effectsOff.store(false);
    g_trackedN = 0;
    restorePolice();
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        unloadHandlerRegister(module, onUnload);
        scriptRegister(module, scriptMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        scriptUnregister(module);
    }
    return TRUE;
}
