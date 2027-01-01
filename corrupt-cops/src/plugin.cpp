// Corrupt Cops (.asi) for GTA VI: ViceHook, with its own page in the Kerosene menu.
// Phase 1: police ignore crimes against criminal-owned places, and non-lethal brawls.
// Classification, attribution and the state machine live in locations.cpp and policy.cpp.
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "natives.h"
#include "kerosene_addon.h"
#include "locations.h"
#include "policy.h"

#define MOD_ID "corruptcops.main"
#define MOD_NAME "Corrupt Cops"
#define MOD_VERSION "0.2.0"

static HMODULE g_module;
static const KeroseneApiV1* volatile g_kerosene;
static Settings g_settings;
static LocationDb g_db;
static Policy g_policy;
static bool g_loadedLocations;
static bool g_weBlocked;
static bool g_firstEnableTold;
static bool g_effectsOff;
static Entity g_tracked[16];
static int g_trackedN;
static int g_dispatchHandle;
static int g_incidentOff;
static char g_statusLocation[128] = "Unknown";
static char g_statusImmunity[128] = "Off";
static KeroItem g_rowEnabled, g_rowHideouts, g_rowBusiness, g_rowBrawls;
static KeroItem g_rowSpill, g_rowGrace, g_rowStrict, g_rowFeedback, g_rowDebug;
static KeroHud g_hud;

static void logBoth(const char* text) {
    logLine(text);
    const KeroseneApiV1* k = g_kerosene;
    if (k && KEROSENE_API_HAS(k, log) && k->log) k->log(k->context, 0, text);
}

static void restorePolice() {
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
    g_policy.reset();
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
    const KeroseneApiV1* k = g_kerosene;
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
}

static uint64_t pedFaction(Ped ped) {
    const int faction = ENTITY::VI_GET_ENTITY_FACTION(ped);
    if (faction) return static_cast<uint64_t>(static_cast<uint32_t>(faction));
    return PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
}

static Role classifyRole(Ped ped, uint64_t faction) {
    const int factionId = ENTITY::VI_GET_ENTITY_FACTION(ped);
    if (factionId && _UNNAMED::VI_IS_FACTION_OF_TYPE(factionId, 2)) return Role::Cop;
    // Law hashes are not surveyed yet. A readable non-law faction is a civilian or holder.
    if (factionId == 1) return Role::Civilian;
    if (factionId == 3) return Role::GuardNpc;
    if (factionId == 4) return Role::GuardLaw;
    if (faction) return Role::Holder;  // matched against the location's faction list later
    const int guard = PED::VI_GET_GUARD_PED_STATE(ped);
    if (guard) return Role::GuardNpc;
    return Role::Unknown;
}

static Attack currentAttack(Ped me) {
    alignas(16) uint32_t weaponBuf[4] = {};
    WEAPON::GET_CURRENT_PED_WEAPON(me, reinterpret_cast<Any>(weaponBuf), 0, FALSE);
    const Hash weapon = weaponBuf[0];
    if (PED::IS_PED_SHOOTING(me)) return Attack::Gun;
    if (weapon && weapon != 0x5595784F && WEAPON::IS_WEAPON_MELEE_WEAPON(weapon)) return Attack::MeleeWeapon;
    if (weapon && weapon != 0x5595784F) return Attack::Gun;
    if (PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) && !PED::IS_PED_IN_MELEE_COMBAT(me)) return Attack::Vehicle;
    return Attack::Unarmed;
}

static void fillPlace(Crime& c, Ped who) {
    c.robbery = _UNNAMED::VI_GET_ROBBERY_LOCATION_OF_PED(who, TRUE);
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
        const bool combat = PED::IS_PED_IN_COMBAT(ped, me) || PED::IS_PED_IN_MELEE_COMBAT(me);
        if (!damaged && !combat) continue;
        c.identified = true;
        fillPlace(c, ped);
        c.faction = pedFaction(ped);
        c.role = classifyRole(ped, c.faction);
        for (const Location& loc : g_db.rows)
            if (listedHolder(loc, c.faction)) c.role = Role::Holder;
        c.dead = PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || PED::IS_PED_FATALLY_INJURED(ped) || ENTITY::IS_ENTITY_DEAD(ped);
        c.unreadable = false;
        w.crimes.push_back(c);
        bool seen = false;
        for (int t = 0; t < g_trackedN; t++)
            if (g_tracked[t] == ped) seen = true;
        if (!seen && g_trackedN < 16) g_tracked[g_trackedN++] = ped;
    }
    for (int t = 0; t < g_trackedN; t++) {
        if (ENTITY::DOES_ENTITY_EXIST(g_tracked[t])) continue;
        Crime gone;
        gone.identified = true;
        gone.kind = TargetKind::Ped;
        gone.pedId = static_cast<int>(g_tracked[t].a & 0x7fffffff);
        gone.vanished = true;
        gone.role = Role::Civilian;
        w.crimes.push_back(gone);
    }

    if (_UNNAMED::VI_DOES_PED_HAVE_ROBBER_COMPONENT(me)) {
        Crime theft;
        theft.identified = true;
        theft.kind = TargetKind::Place;
        theft.theft = true;
        theft.role = Role::Civilian;
        fillPlace(theft, me);
        w.crimes.push_back(theft);
    }

    Hash robbery = _UNNAMED::VI_GET_ROBBERY_LOCATION_OF_PED(me, TRUE);
    if (robbery) {
        Crime c;
        c.identified = true;
        c.kind = TargetKind::Place;
        c.role = Role::Holder;
        fillPlace(c, me);
        c.robbery = robbery;
        w.crimes.push_back(c);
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
                if (g_settings.debug)
                    logBoth("[CorruptCops] debug wanted block already set by someone else; standing down");
                return false;
            }
            MISC::VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(me, TRUE);
            g_weBlocked = true;  // only when we set the block
        }
        const int now = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
        if (now > w.stars && d.mayClearStars && g_policy.starsBefore() == 0) {
            PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me);
        }
        // Never raise stars. Never clear when stars_before > 0.
    } else if (g_weBlocked || g_dispatchHandle || g_incidentOff) {
        restorePolice();
    }
    return true;
}

static void showFeedback(const Decision& d) {
    if (!d.immune || !g_policy.encounterNotice()) return;
    g_policy.clearNotice();
    if (g_settings.feedback == 0) return;
    const char* line = "No units dispatched. This address isn't on the payroll.";
    const KeroseneApiV1* k = g_kerosene;
    if (g_settings.feedback == 2) {
        if (hudTextCard("Precinct (Do Not Save)", "Heard shots at the old stash house. Anyway, lunch.", 0, 6.f, 0)) return;
    }
    if (k && k->kerosene_minor >= 15 && KEROSENE_API_HAS(k, game_show) && k->game_show) {
        if (k->game_show(k->context, KEROSENE_GAME_NOTICE, line, nullptr) == KEROSENE_OK) return;
    }
    if (k && k->notify) k->notify(k->context, line);
    else showNotification(line);
}

static void KEROSENE_CALL drawDebug(void*, const KeroHudFrameV1* frame) {
    const KeroseneApiV1* k = g_kerosene;
    if (!k || !frame) return;
    char line[160];
    snprintf(line, sizeof line, "%s", g_statusLocation);
    k->draw_text(k->context, 8, 8, line, 16, 0xFFFFFFFF, 0);
    k->draw_text(k->context, 8, 28, g_statusImmunity, 16, 0xFFFFFFFF, 0);
    snprintf(line, sizeof line, "stars %d", PLAYER::GET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_PED_ID()));
    k->draw_text(k->context, 8, 48, line, 16, 0xFFFFFFFF, 0);
}

static void tickMod() {
    if (!g_loadedLocations) loadLocations();
    if (g_effectsOff) {
        restorePolice();
        return;
    }
    World w = readWorld();
    // Attribution: if stars rose and we cannot name the crime, mark attribution failed.
    static int lastStars = 0;
    if (w.stars > lastStars && w.crimes.empty()) w.attributionOk = false;
    lastStars = w.stars;

    Decision d = g_policy.tick(w, g_settings, g_db);
    snprintf(g_statusLocation, sizeof g_statusLocation, "%s", g_policy.statusLocation().c_str());
    snprintf(g_statusImmunity, sizeof g_statusImmunity, "%s", g_policy.statusImmunity().c_str());
    if (g_settings.debug) {
        for (const std::string& line : g_policy.debugLines()) {
            char buf[560];
            snprintf(buf, sizeof buf, "[CorruptCops] %s", line.c_str());
            logBoth(buf);
        }
    }
    if (applyDecision(d, w)) showFeedback(d);
    const KeroseneApiV1* k = g_kerosene;
    if (k && g_hud && KEROSENE_API_HAS(k, hud_set_visible)) k->hud_set_visible(k->context, g_hud, g_settings.debug ? 1 : 0);
}

static void KEROSENE_CALL onEnabled(void*, int32_t v) {
    g_settings.enabled = v != 0;
    if (g_settings.enabled) g_effectsOff = false;
    if (g_settings.enabled) {
        g_loadedLocations = false;
        loadLocations();
    }
    if (g_settings.enabled && !g_firstEnableTold) {
        g_firstEnableTold = true;
        const char* line = "Corrupt Cops: the cops only protect who pays them. Criminal turf doesn't pay.";
        const KeroseneApiV1* k = g_kerosene;
        if (k && k->notify) k->notify(k->context, line);
        else showNotification(line);
    }
    if (!g_settings.enabled) restorePolice();
}
static void KEROSENE_CALL onHideouts(void*, int32_t v) { g_settings.hideouts = v != 0; }
static void KEROSENE_CALL onBusiness(void*, int32_t v) { g_settings.businesses = v != 0; }
static void KEROSENE_CALL onBrawls(void*, int32_t v) { g_settings.brawls = v != 0; }
static void KEROSENE_CALL onSpill(void*, int32_t v) { g_settings.spilloverM = v; }
static void KEROSENE_CALL onGrace(void*, int32_t v) { g_settings.graceS = v; }
static void KEROSENE_CALL onStrict(void*, int32_t v) { g_settings.strictness = static_cast<Strictness>(v); }
static void KEROSENE_CALL onFeedback(void*, int32_t v) { g_settings.feedback = v; }
static void KEROSENE_CALL onDebug(void*, int32_t v) { g_settings.debug = v != 0; }
static void KEROSENE_CALL onReset(void*) {
    const KeroseneApiV1* k = g_kerosene;
    g_settings = Settings{};
    if (!k) return;
    if (g_rowEnabled) k->item_set_toggle(k->context, g_rowEnabled, 0);
    if (g_rowHideouts) k->item_set_toggle(k->context, g_rowHideouts, 1);
    if (g_rowBusiness) k->item_set_toggle(k->context, g_rowBusiness, 1);
    if (g_rowBrawls) k->item_set_toggle(k->context, g_rowBrawls, 1);
    if (g_rowSpill) k->item_set_int(k->context, g_rowSpill, 40);
    if (g_rowGrace) k->item_set_int(k->context, g_rowGrace, 10);
    if (g_rowStrict) k->item_set_list(k->context, g_rowStrict, 1);
    if (g_rowFeedback) k->item_set_list(k->context, g_rowFeedback, 1);
    if (g_rowDebug) k->item_set_toggle(k->context, g_rowDebug, 0);
    restorePolice();
}
static void KEROSENE_CALL textLocation(void*, char* out, uint32_t cap) { snprintf(out, cap, "%s", g_statusLocation); }
static void KEROSENE_CALL textImmunity(void*, char* out, uint32_t cap) { snprintf(out, cap, "%s", g_statusImmunity); }

static void KEROSENE_CALL onEvent(void*, const KeroEventV1* e) {
    if (!e) return;
    if (e->type == KEROSENE_EVENT_EFFECTS_OFF) {
        g_effectsOff = true;
        restorePolice();
    } else if (e->type == KEROSENE_EVENT_PLAYER_DIED) restorePolice();
}

static void buildMenu(const KeroseneApiV1* api) {
    void* c = api->context;
    const KeroMenu page = api->menu_create(c, MOD_NAME);
    g_rowEnabled = api->add_toggle(c, page, "Corrupt Cops enabled", "Police ignore crimes against criminal-owned places.", 0, onEnabled, nullptr);
    api->item_set_saved(c, g_rowEnabled, 1);
    g_rowHideouts = api->add_toggle(c, page, "Gang hideouts", "Ignore crimes at gang hideouts and compounds.", 1, onHideouts, nullptr);
    api->item_set_saved(c, g_rowHideouts, 1);
    g_rowBusiness = api->add_toggle(c, page, "Criminal businesses", "Ignore crimes at drug sites, stash houses and chop shops.", 1, onBusiness, nullptr);
    api->item_set_saved(c, g_rowBusiness, 1);
    g_rowBrawls = api->add_toggle(c, page, "Brawls don't draw stars", "Non-lethal fist fights give no stars anywhere, except with cops.", 1, onBrawls, nullptr);
    api->item_set_saved(c, g_rowBrawls, 1);
    g_rowSpill = api->add_int(c, page, "Spillover radius", "How far outside a criminal place the fight can spill and still be ignored.", 40, 0, 150, 5, "%d m", onSpill, nullptr);
    api->item_set_saved(c, g_rowSpill, 1);
    g_rowGrace = api->add_int(c, page, "Spillover grace time", "How long after the last attack on the gang the ignore still holds.", 10, 0, 60, 1, "%d s", onGrace, nullptr);
    api->item_set_saved(c, g_rowGrace, 1);
    static const char* strictOpts[] = {"Strict", "Normal", "Loose"};
    g_rowStrict = api->add_list(c, page, "Strictness", "Strict: only the core, no spillover. Loose: also their grounds and owned vehicles.", strictOpts, 3, 1, onStrict, nullptr);
    api->item_set_saved(c, g_rowStrict, 1);
    static const char* feedOpts[] = {"Off", "Notice", "Phone"};
    g_rowFeedback = api->add_list(c, page, "Feedback", "How the mod tells you the cops aren't coming.", feedOpts, 3, 1, onFeedback, nullptr);
    api->item_set_saved(c, g_rowFeedback, 1);
    g_rowDebug = api->add_toggle(c, page, "Debug overlay", "Show the current location, its class, the reason and immunity.", 0, onDebug, nullptr);
    api->item_set_saved(c, g_rowDebug, 1);
    api->add_action(c, page, "Reset to defaults", "Put every Corrupt Cops setting back to its default.", onReset, nullptr);
    api->add_header(c, page, "Status");
    api->add_info(c, page, "Current location", "Where the last classified crime was.", textLocation, nullptr);
    api->add_info(c, page, "Immunity", "Whether the last crime was ignored.", textImmunity, nullptr);

    if (KEROSENE_API_HAS(api, subscribe)) {
        api->subscribe(c, KEROSENE_EVENT_EFFECTS_OFF, onEvent, nullptr);
        api->subscribe(c, KEROSENE_EVENT_PLAYER_DIED, onEvent, nullptr);
        api->subscribe(c, KEROSENE_EVENT_MISSION_STARTED, onEvent, nullptr);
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
    g_kerosene = api;
    buildMenu(api);
    logBoth("[CorruptCops] page made in the Kerosene menu");
    return KEROSENE_OK;
}

KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {
    restorePolice();
    g_kerosene = nullptr;
}
}

static void onSelectViceHook(int, int item, int, void*) {
    if (item == 0) onEnabled(nullptr, g_settings.enabled ? 0 : 1);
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
    g_effectsOff = false;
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
