#include "presence.h"

#include "main.h"
#include "natives.h"

#include <cmath>
#include <cstdio>

// Scan cap: nearest 64 peds within 100 m.
// Tracking table: 64 fixed slots. No heap allocation on the scan path.
static constexpr int kScanCap = 80;
static constexpr int kTrackCap = 64;
static constexpr float kScanRadius = 100.f;
static constexpr float kNearRadius = 50.f;
static constexpr uint32_t kIdleScanMs = 2000;
static constexpr uint32_t kCombatScanMs = 1000;
static constexpr uint32_t kBodyMs = 1000;
static constexpr uint32_t kIdleHeartbeatMs = 10000;
static constexpr uint32_t kTailMs = 60000;
static constexpr uint64_t kCivRel = 0x2836dad;

enum PedLife { LifeAlive = 0, LifeKo = 1, LifeDead = 2 };

struct TrackedPed {
    uint64_t a = 0;
    uint64_t b = 0;
    int life = LifeAlive;
    uint64_t faction = 0;
    uint64_t rel = 0;
    bool listed = false;
    bool cop = false;
    bool readable = false;
    float dist = 0;
    uint32_t bodySinceMs = 0;
    uint32_t lastBodyLogMs = 0;
    bool used = false;
    bool seen = false;
};

struct Counts {
    int total = 0;
    int gang = 0;
    int other = 0;
    int civ = 0;
    int cop = 0;
    int dead = 0;
    int ko = 0;
    int r50Total = 0;
    int r50Gang = 0;
    int r50Civ = 0;
};

struct HashBin {
    uint64_t hash = 0;
    int count = 0;
    bool listed = false;
};

static TrackedPed g_track[kTrackCap];
static Counts g_lastCounts;
static bool g_haveLast = false;
static uint32_t g_lastScanMs = 0;
static uint32_t g_lastLogMs = 0;
static uint32_t g_lastDeathMs = 0;
static uint32_t g_lastBodyPassMs = 0;
static bool g_inTail = false;
static bool g_capTold = false;
static int g_lastWanted = -1;
static uint64_t g_lastRobbery = 0;
static uint64_t g_lastInterior = 0;
static uint64_t g_lastRoom = 0;
static bool g_lastAlarm = false;
static uint32_t g_seq = 0;
static PresenceLogFn g_log = nullptr;

static void logPresence(const char* text) {
    if (g_log) g_log(text);
    else logLine(text);
}

void presenceSetLogger(PresenceLogFn fn) { g_log = fn; }

static uint32_t nextSeq() { return ++g_seq; }

// Same as plugin pedFaction: entity faction, else relationship group.
// Dead peds still take this path. A 0 faction is not forced, and the ped is not skipped.
static bool readFactionRel(Ped ped, uint64_t& faction, uint64_t& rel) {
    faction = 0;
    rel = 0;
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    if (!ENTITY::GET_ENTITY_MODEL(ped)) return false;
    const int raw = ENTITY::VI_GET_ENTITY_FACTION(ped);
    rel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
    faction = raw ? static_cast<uint64_t>(static_cast<uint32_t>(raw)) : rel;
    return true;
}

static uint64_t presencePedFaction(Ped ped) {
    uint64_t faction = 0, rel = 0;
    if (readFactionRel(ped, faction, rel)) return faction;
    const int raw = ENTITY::VI_GET_ENTITY_FACTION(ped);
    if (raw) return static_cast<uint64_t>(static_cast<uint32_t>(raw));
    return PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
}

void presenceReset() {
    for (int i = 0; i < kTrackCap; i++) g_track[i] = TrackedPed{};
    g_lastCounts = Counts{};
    g_haveLast = false;
    g_lastScanMs = 0;
    g_lastLogMs = 0;
    g_lastDeathMs = 0;
    g_lastBodyPassMs = 0;
    g_inTail = false;
    g_capTold = false;
    g_lastWanted = -1;
    g_lastRobbery = 0;
    g_lastInterior = 0;
    g_lastRoom = 0;
    g_lastAlarm = false;
}

static bool listedHash(const std::vector<uint64_t>& list, uint64_t hash) {
    if (!hash) return false;
    for (uint64_t h : list)
        if (h == hash) return true;
    return false;
}

static bool tryReadCopNative(Ped ped, bool& isCop) {
    isCop = false;
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    if (!ENTITY::GET_ENTITY_MODEL(ped)) return false;
    isCop = _UNNAMED::_0xCC532654BF7AE433(ped) == TRUE;
    return true;
}

static bool isCopPed(Ped ped, uint64_t faction, uint64_t rel, const std::vector<uint64_t>& lawHashes) {
    bool nativeCop = false;
    if (tryReadCopNative(ped, nativeCop) && nativeCop) return true;
    if (listedHash(lawHashes, faction) || listedHash(lawHashes, rel)) return true;
    return false;
}

static int gangPct(int gang, int total) {
    if (total <= 0) return 0;
    return static_cast<int>(std::lround(100.0 * static_cast<double>(gang) / static_cast<double>(total)));
}

static bool countsDiffer(const Counts& a, const Counts& b) {
    return a.total != b.total || a.gang != b.gang || a.other != b.other || a.civ != b.civ || a.cop != b.cop ||
           a.dead != b.dead || a.ko != b.ko || a.r50Total != b.r50Total || a.r50Gang != b.r50Gang || a.r50Civ != b.r50Civ;
}

static float dist3(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

static int findTrack(uint64_t a, uint64_t b) {
    for (int i = 0; i < kTrackCap; i++)
        if (g_track[i].used && g_track[i].a == a && g_track[i].b == b) return i;
    return -1;
}

static int allocTrack() {
    for (int i = 0; i < kTrackCap; i++)
        if (!g_track[i].used) return i;
    return -1;
}

static void logDeath(const TrackedPed& t) {
    char buf[220];
    snprintf(buf, sizeof buf, "[CorruptCops] presence-death faction=0x%llx listed=%d cop=%d dist=%.1f seq=%u",
             static_cast<unsigned long long>(t.faction), t.listed ? 1 : 0, t.cop ? 1 : 0, t.dist, nextSeq());
    logPresence(buf);
}

static void logDespawn(const TrackedPed& t) {
    char buf[220];
    snprintf(buf, sizeof buf, "[CorruptCops] presence-despawn faction=0x%llx listed=%d cop=%d dist=%.1f seq=%u",
             static_cast<unsigned long long>(t.faction), t.listed ? 1 : 0, t.cop ? 1 : 0, t.dist, nextSeq());
    logPresence(buf);
}

static void logBody(const TrackedPed& t, uint32_t nowMs) {
    const uint32_t ageS = t.bodySinceMs == 0 ? 0 : (nowMs - t.bodySinceMs) / 1000u;
    char buf[220];
    snprintf(buf, sizeof buf, "[CorruptCops] presence-body faction=0x%llx rel=0x%llx readable=%d age=%us seq=%u",
             static_cast<unsigned long long>(t.faction), static_cast<unsigned long long>(t.rel), t.readable ? 1 : 0, ageS,
             nextSeq());
    logPresence(buf);
}

static void logCapOnce() {
    if (g_capTold) return;
    g_capTold = true;
    char buf[96];
    snprintf(buf, sizeof buf, "[CorruptCops] presence-cap slots=%d seq=%u", kTrackCap, nextSeq());
    logPresence(buf);
}

static void readPlaceKeys(Ped me, uint64_t& robbery, uint64_t& interior, uint64_t& room) {
    robbery = 0;
    interior = 0;
    room = 0;
    if (!me.valid()) return;
    robbery = _UNNAMED::VI_GET_ROBBERY_LOCATION_OF_PED(me, TRUE);
    const int interiorId = INTERIOR::GET_INTERIOR_FROM_ENTITY(me);
    if (interiorId) {
        alignas(16) float pos[4] = {};
        alignas(16) uint32_t nameBuf[4] = {};
        INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(interiorId, reinterpret_cast<Any>(pos), reinterpret_cast<Any>(nameBuf));
        interior = nameBuf[0];
        room = INTERIOR::GET_ROOM_KEY_FROM_ENTITY(me);
    }
}

static const char* matchRow(const LocationDb& db, uint64_t robbery, uint64_t interior, uint64_t room) {
    const Location* loc = nullptr;
    if (robbery) loc = findByRobbery(db, robbery);
    if (!loc && interior) loc = findByInterior(db, interior, room, room != 0);
    return loc ? loc->id.c_str() : "none";
}

static void logPlaceEvent(const char* kind, uint64_t robbery, uint64_t interior, uint64_t room, const LocationDb& db) {
    char buf[240];
    snprintf(buf, sizeof buf,
             "[CorruptCops] presence-event kind=%s robbery=0x%llx interior=0x%llx room=0x%llx match=%s seq=%u", kind,
             static_cast<unsigned long long>(robbery), static_cast<unsigned long long>(interior),
             static_cast<unsigned long long>(room), matchRow(db, robbery, interior, room), nextSeq());
    logPresence(buf);
}

static void tickWanted(Ped me, uint32_t nowMs) {
    if (!me.valid()) return;
    const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
    if (g_lastWanted >= 0 && stars != g_lastWanted) {
        char buf[128];
        snprintf(buf, sizeof buf, "[CorruptCops] wanted from=%d to=%d t=%u seq=%u", g_lastWanted, stars, nowMs, nextSeq());
        logPresence(buf);
    }
    g_lastWanted = stars;
}

static void tickPlaceEvents(Ped me, const LocationDb& db) {
    uint64_t robbery = 0, interior = 0, room = 0;
    readPlaceKeys(me, robbery, interior, room);
    const bool alarm = robbery && STREAMING::VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE(robbery) == TRUE;
    const bool keysChanged = robbery != g_lastRobbery || interior != g_lastInterior || room != g_lastRoom;
    if (robbery && keysChanged) logPlaceEvent("robbery", robbery, interior, room, db);
    if (alarm && (!g_lastAlarm || keysChanged)) logPlaceEvent("alarm", robbery, interior, room, db);
    g_lastRobbery = robbery;
    g_lastInterior = interior;
    g_lastRoom = room;
    g_lastAlarm = alarm;
}

// Combat / wanted / hostility. Fail toward more logging if a read looks unusable.
static bool combatMode(Ped me, const Vector3& origin, Entity* nearPeds, int n, uint32_t nowMs) {
    if (g_inTail && g_lastDeathMs != 0 && nowMs - g_lastDeathMs < kTailMs) return true;
    if (g_inTail && (g_lastDeathMs == 0 || nowMs - g_lastDeathMs >= kTailMs)) g_inTail = false;

    if (!me.valid()) return true;
    const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
    if (stars > 0) return true;
    if (PED::IS_PED_IN_MELEE_COMBAT(me)) return true;

    const int limit = n < kScanCap ? n : kScanCap;
    for (int i = 0; i < limit; i++) {
        Ped ped = nearPeds[i];
        if (!ped.valid() || ped == me || !ENTITY::DOES_ENTITY_EXIST(ped)) continue;
        Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, FALSE);
        if (dist3(origin, p) > kScanRadius) continue;
        if (PED::IS_PED_IN_COMBAT(ped, me) || PED::IS_PED_IN_COMBAT(me, ped)) return true;
        const Hash rel = PED::GET_RELATIONSHIP_BETWEEN_PEDS(ped, me);
        if (rel == 4 || rel == 5 || rel > 5) return true;
    }
    return false;
}

static void addBin(HashBin* bins, int& n, uint64_t hash, bool listed) {
    for (int i = 0; i < n; i++) {
        if (bins[i].hash == hash) {
            bins[i].count++;
            bins[i].listed = bins[i].listed || listed;
            return;
        }
    }
    if (n < kScanCap) {
        bins[n].hash = hash;
        bins[n].count = 1;
        bins[n].listed = listed;
        n++;
    }
}

static void sortTop(HashBin* bins, int n) {
    for (int i = 0; i < n; i++) {
        int best = i;
        for (int j = i + 1; j < n; j++)
            if (bins[j].count > bins[best].count) best = j;
        if (best != i) {
            HashBin tmp = bins[i];
            bins[i] = bins[best];
            bins[best] = tmp;
        }
    }
}

static bool anyBodyTracked() {
    for (int i = 0; i < kTrackCap; i++)
        if (g_track[i].used && (g_track[i].life == LifeDead || g_track[i].life == LifeKo)) return true;
    return false;
}

void tickPresence(const Settings& settings, const LocationDb& db, uint32_t nowMs, bool forceEvent,
                  const std::vector<uint64_t>& lawHashes) {
    if (!settings.enabled || !settings.presenceLog || !settings.debug) {
        if (g_haveLast || g_lastScanMs || g_lastWanted >= 0) presenceReset();
        return;
    }

    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 origin = me.valid() ? ENTITY::GET_ENTITY_COORDS(me, FALSE) : Vector3{};
    Entity nearPeds[kScanCap];
    int n = 0;
    if (me.valid()) n = worldGetNear(VH_WORLD_PEDS, &origin, kScanRadius, nearPeds, kScanCap);
    if (n < 0) n = 0;

    tickPlaceEvents(me, db);

    const bool combat = combatMode(me, origin, nearPeds, n, nowMs);
    const bool bodies = anyBodyTracked();
    const uint32_t interval = (combat || bodies) ? kCombatScanMs : kIdleScanMs;
    const bool scanDue = forceEvent || g_lastScanMs == 0 || nowMs - g_lastScanMs >= interval;
    const bool bodyDue = bodies && (g_lastBodyPassMs == 0 || nowMs - g_lastBodyPassMs >= kBodyMs);
    if (!scanDue && !bodyDue) {
        tickWanted(me, nowMs);
        return;
    }
    if (scanDue) g_lastScanMs = nowMs;

    Counts counts;
    HashBin factions[kScanCap];
    HashBin rels[kScanCap];
    int factionN = 0;
    int relN = 0;
    for (int i = 0; i < kTrackCap; i++) g_track[i].seen = false;

    uint64_t interior = 0, room = 0, robbery = 0;
    readPlaceKeys(me, robbery, interior, room);

    const int limit = n < kScanCap ? n : kScanCap;
    for (int i = 0; i < limit; i++) {
        Ped ped = nearPeds[i];
        if (!ped.valid() || (me.valid() && ped == me)) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(ped)) continue;
        Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, FALSE);
        const float dist = dist3(origin, p);
        if (dist > kScanRadius) continue;

        uint64_t faction = 0, rel = 0;
        const bool readable = readFactionRel(ped, faction, rel);
        if (!readable) faction = presencePedFaction(ped);
        const bool cop = isCopPed(ped, faction, rel, lawHashes);
        const bool listed = !cop && inFactionUnion(db, faction);
        const bool dead = PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || ENTITY::IS_ENTITY_DEAD(ped);
        const bool ko = !dead && PED::WAS_PED_KNOCKED_OUT(ped);
        const int life = dead ? LifeDead : (ko ? LifeKo : LifeAlive);

        counts.total++;
        if (cop) counts.cop++;
        else if (listed) counts.gang++;
        else if (faction && faction != kCivRel) counts.other++;
        else counts.civ++;
        if (dead) counts.dead++;
        if (ko) counts.ko++;
        if (dist <= kNearRadius) {
            counts.r50Total++;
            if (!cop && listed) counts.r50Gang++;
            if (!cop && !listed && (!faction || faction == kCivRel)) counts.r50Civ++;
        }
        addBin(factions, factionN, faction, listed);
        addBin(rels, relN, rel, false);

        int slot = findTrack(ped.a, ped.b);
        if (slot < 0) {
            slot = allocTrack();
            if (slot < 0) {
                logCapOnce();
                continue;
            }
            TrackedPed& t = g_track[slot];
            t.used = true;
            t.a = ped.a;
            t.b = ped.b;
            t.life = life;
            if (life != LifeAlive) t.bodySinceMs = nowMs;
        }
        TrackedPed& t = g_track[slot];
        t.seen = true;
        t.faction = faction;
        t.rel = rel;
        t.listed = listed;
        t.cop = cop;
        t.readable = readable;
        t.dist = dist;
        if (life > t.life) {
            logDeath(t);
            t.life = life;
            if (t.bodySinceMs == 0) t.bodySinceMs = nowMs;
            g_lastDeathMs = nowMs;
            g_inTail = true;
        } else {
            t.life = life;
            if (life != LifeAlive && t.bodySinceMs == 0) t.bodySinceMs = nowMs;
        }
        if ((t.life == LifeDead || t.life == LifeKo) &&
            (t.lastBodyLogMs == 0 || nowMs - t.lastBodyLogMs >= kBodyMs)) {
            logBody(t, nowMs);
            t.lastBodyLogMs = nowMs;
        }
    }

    for (int i = 0; i < kTrackCap; i++) {
        TrackedPed& t = g_track[i];
        if (!t.used || t.seen) continue;
        if (t.life == LifeDead || t.life == LifeKo) logDespawn(t);
        t = TrackedPed{};
    }
    if (bodyDue || bodies) g_lastBodyPassMs = nowMs;

    tickWanted(me, nowMs);

    if (!scanDue) return;

    const bool changed = !g_haveLast || countsDiffer(counts, g_lastCounts);
    bool emit = forceEvent || changed;
    if (!emit && !combat && g_lastLogMs != 0 && nowMs - g_lastLogMs >= kIdleHeartbeatMs) emit = true;
    if (!emit && !combat && g_lastLogMs == 0) emit = true;
    if (!emit) return;

    sortTop(factions, factionN);
    sortTop(rels, relN);
    char line[960];
    int used = snprintf(line, sizeof line,
                        "[CorruptCops] presence t=%u coords=%.1f,%.1f,%.1f interior=0x%llx room=0x%llx "
                        "total=%d gang=%d(listed) otherfaction=%d civ=%d cop=%d dead=%d ko=%d gangpct=%d "
                        "r50: total=%d gang=%d civ=%d gangpct=%d",
                        nowMs, origin.x, origin.y, origin.z, static_cast<unsigned long long>(interior),
                        static_cast<unsigned long long>(room), counts.total, counts.gang, counts.other, counts.civ,
                        counts.cop, counts.dead, counts.ko, gangPct(counts.gang, counts.total), counts.r50Total,
                        counts.r50Gang, counts.r50Civ, gangPct(counts.r50Gang, counts.r50Total));
    const int topF = factionN < 5 ? factionN : 5;
    for (int i = 0; i < topF && used > 0 && used < static_cast<int>(sizeof line) - 48; i++) {
        const int wrote =
            factions[i].listed
                ? snprintf(line + used, sizeof line - static_cast<size_t>(used), " 0x%llx:%d:listed",
                           static_cast<unsigned long long>(factions[i].hash), factions[i].count)
                : snprintf(line + used, sizeof line - static_cast<size_t>(used), " 0x%llx:%d",
                           static_cast<unsigned long long>(factions[i].hash), factions[i].count);
        if (wrote < 0) break;
        used += wrote;
    }
    const int topR = relN < 5 ? relN : 5;
    for (int i = 0; i < topR && used > 0 && used < static_cast<int>(sizeof line) - 40; i++) {
        const int wrote = snprintf(line + used, sizeof line - static_cast<size_t>(used), " rel 0x%llx:%d",
                                   static_cast<unsigned long long>(rels[i].hash), rels[i].count);
        if (wrote < 0) break;
        used += wrote;
    }
    if (used > 0 && used < static_cast<int>(sizeof line) - 16)
        snprintf(line + used, sizeof line - static_cast<size_t>(used), " seq=%u", nextSeq());
    logPresence(line);
    g_lastCounts = counts;
    g_haveLast = true;
    g_lastLogMs = nowMs;
}
