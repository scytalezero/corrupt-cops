#include "lock.h"

#include "main.h"
#include "natives.h"

#include <cmath>
#include <cstdio>

static constexpr int kLockCap = 16;
static constexpr int kScanCap = 80;
static constexpr float kScanRadius = 50.f;
static constexpr float kLockRadius = 150.f;
static constexpr int kMinGang = 3;
static constexpr uint64_t kCivRel = 0x2836dad;
static constexpr uint64_t kCivFaction = 0xe884f9b9;

// Hash-database relationship groups for animals. IS_PED_HUMAN is the first check.
static constexpr uint64_t kAnimalRels[] = {
    0x76694550,  // rel_wild_animal_bird
    0xd23f79cc,  // rel_wild_animal
    0xc503406a,  // rel_wild_animal_predator
    0x9ba3f8c6,  // rel_domesticated_animal
    0xb0bf2ed0,  // rel_hen_animal
    0xecf48fb5,  // rel_boar
    0x3505519e,  // rel_alligator
};

struct GangPed {
    float x = 0, y = 0, z = 0;
    uint64_t faction = 0;
};

struct Lock {
    bool used = false;
    int id = 0;
    float x = 0, y = 0, z = 0;
    float radius = kLockRadius;
    int gang = 0;
    int humans = 0;
    int pct = 0;
    uint64_t faction = 0;
    bool noticeShown = false;
};

static Lock g_locks[kLockCap];
static int g_nextId = 1;
static LockLogFn g_log = nullptr;
static bool g_noticePending = false;
static int g_noticeId = 0;

static void logLock(const char* text) {
    if (g_log) g_log(text);
    else logLine(text);
}

void lockSetLogger(LockLogFn fn) { g_log = fn; }

void lockReset() {
    for (int i = 0; i < kLockCap; i++) g_locks[i] = Lock{};
    g_nextId = 1;
    g_noticePending = false;
    g_noticeId = 0;
}

void lockOnJump() {
    // Locks stay for the session. A jump only drops a pending lock notice so a
    // stale arrival cannot fire after the player has already left.
    g_noticePending = false;
}

static float dist3(float ax, float ay, float az, float bx, float by, float bz) {
    const float dx = ax - bx, dy = ay - by, dz = az - bz;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

static bool listedHash(const std::vector<uint64_t>& list, uint64_t hash) {
    if (!hash) return false;
    for (uint64_t h : list)
        if (h == hash) return true;
    return false;
}

bool animalRel(uint64_t hash) {
    if (!hash) return false;
    for (uint64_t h : kAnimalRels)
        if (h == hash) return true;
    return false;
}

static bool isHumanPed(Ped ped, uint64_t faction, uint64_t rel) {
    if (animalRel(faction) || animalRel(rel)) return false;
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    if (!ENTITY::GET_ENTITY_MODEL(ped)) return true;
    return PED::IS_PED_HUMAN(ped) == TRUE;
}

static bool tryReadCopNative(Ped ped, bool& isCop) {
    isCop = false;
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    if (!ENTITY::GET_ENTITY_MODEL(ped)) return false;
    isCop = _UNNAMED::_0xCC532654BF7AE433(ped) == TRUE;
    return true;
}

static uint64_t pedFactionRel(Ped ped, uint64_t& rel) {
    rel = 0;
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return 0;
    rel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
    const int raw = ENTITY::VI_GET_ENTITY_FACTION(ped);
    if (raw) return static_cast<uint64_t>(static_cast<uint32_t>(raw));
    return rel;
}

bool playerInLock(float x, float y, float z, int& lockId) {
    lockId = 0;
    for (int i = 0; i < kLockCap; i++) {
        if (!g_locks[i].used) continue;
        if (dist3(x, y, z, g_locks[i].x, g_locks[i].y, g_locks[i].z) <= g_locks[i].radius) {
            lockId = g_locks[i].id;
            return true;
        }
    }
    return false;
}

bool lockNoticePending() { return g_noticePending; }
int lockNoticeId() { return g_noticeId; }

void markLockNoticeShown() {
    g_noticePending = false;
    for (int i = 0; i < kLockCap; i++)
        if (g_locks[i].used && g_locks[i].id == g_noticeId) g_locks[i].noticeShown = true;
}

static int findLockSlot() {
    for (int i = 0; i < kLockCap; i++)
        if (!g_locks[i].used) return i;
    return -1;
}

static bool centreInsideExisting(float x, float y, float z) {
    int id = 0;
    return playerInLock(x, y, z, id);
}

void tickLocks(const Settings& settings, const LocationDb& db, uint32_t nowMs,
               const std::vector<uint64_t>& lawHashes) {
    (void)nowMs;
    if (!settings.enabled) return;

    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return;
    Vector3 origin = ENTITY::GET_ENTITY_COORDS(me, FALSE);
    Entity nearPeds[kScanCap];
    int n = worldGetNear(VH_WORLD_PEDS, &origin, kScanRadius, nearPeds, kScanCap);
    if (n < 0) n = 0;

    GangPed gangPeds[kScanCap];
    int gangN = 0;
    int humans = 0;
    uint64_t factionCountHash[kScanCap];
    int factionCountN[kScanCap];
    int factionBins = 0;

    const int limit = n < kScanCap ? n : kScanCap;
    for (int i = 0; i < limit; i++) {
        Ped ped = nearPeds[i];
        if (!ped.valid() || ped == me) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(ped)) continue;
        Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, FALSE);
        if (dist3(origin.x, origin.y, origin.z, p.x, p.y, p.z) > kScanRadius) continue;

        uint64_t rel = 0;
        const uint64_t faction = pedFactionRel(ped, rel);
        if (!isHumanPed(ped, faction, rel)) continue;
        humans++;

        bool nativeCop = false;
        const bool cop = (tryReadCopNative(ped, nativeCop) && nativeCop) || listedHash(lawHashes, faction) ||
                         listedHash(lawHashes, rel);
        const bool listed = !cop && inFactionUnion(db, faction);
        if (!listed) continue;
        if (gangN < kScanCap) {
            gangPeds[gangN].x = p.x;
            gangPeds[gangN].y = p.y;
            gangPeds[gangN].z = p.z;
            gangPeds[gangN].faction = faction;
            gangN++;
        }
        int bin = -1;
        for (int b = 0; b < factionBins; b++)
            if (factionCountHash[b] == faction) bin = b;
        if (bin < 0 && factionBins < kScanCap) {
            bin = factionBins++;
            factionCountHash[bin] = faction;
            factionCountN[bin] = 0;
        }
        if (bin >= 0) factionCountN[bin]++;
    }

    if (humans <= 0 || gangN < kMinGang) return;
    const int pct = humans > 0 ? static_cast<int>((100 * gangN + humans / 2) / humans) : 0;
    if (gangN * 100 < 50 * humans) return;

    float cx = 0, cy = 0, cz = 0;
    for (int i = 0; i < gangN; i++) {
        cx += gangPeds[i].x;
        cy += gangPeds[i].y;
        cz += gangPeds[i].z;
    }
    cx /= static_cast<float>(gangN);
    cy /= static_cast<float>(gangN);
    cz /= static_cast<float>(gangN);

    // Dedupe: a new centre inside an existing 150 m lock is the same territory.
    if (centreInsideExisting(cx, cy, cz)) return;

    const int slot = findLockSlot();
    if (slot < 0) return;

    uint64_t dominant = 0;
    int best = 0;
    for (int b = 0; b < factionBins; b++) {
        if (factionCountN[b] > best) {
            best = factionCountN[b];
            dominant = factionCountHash[b];
        }
    }

    Lock& lock = g_locks[slot];
    lock.used = true;
    lock.id = g_nextId++;
    lock.x = cx;
    lock.y = cy;
    lock.z = cz;
    lock.radius = kLockRadius;
    lock.gang = gangN;
    lock.humans = humans;
    lock.pct = pct;
    lock.faction = dominant;
    lock.noticeShown = false;

    char buf[240];
    snprintf(buf, sizeof buf,
             "[CorruptCops] lock formed id=%d centre=%.1f,%.1f,%.1f radius=%.0f gang=%d humans=%d pct=%d faction=0x%llx",
             lock.id, lock.x, lock.y, lock.z, lock.radius, lock.gang, lock.humans, lock.pct,
             static_cast<unsigned long long>(lock.faction));
    logLock(buf);
    g_noticePending = true;
    g_noticeId = lock.id;
}

// Shared with the presence probe so animal exclusion stays in one list.
bool lockIsCivFaction(uint64_t hash) { return hash == kCivRel || hash == kCivFaction || hash == 0; }
bool lockIsAnimal(Ped ped, uint64_t faction, uint64_t rel) { return !isHumanPed(ped, faction, rel); }
