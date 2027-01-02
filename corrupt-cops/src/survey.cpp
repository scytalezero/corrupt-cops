#include "survey.h"

#include "main.h"
#include "natives.h"

#include <cmath>
#include <cstdio>

static const char* kSpotIds[] = {
    "brians_lockup",
    "kingpin_bowling",
    "watson_bay_safehouse",
    "vespucci_mansion",
    "m7_compound",
    "weed_grow",
};

const char* const* surveySpotIds(int& count) {
    count = static_cast<int>(sizeof kSpotIds / sizeof kSpotIds[0]);
    return kSpotIds;
}

static float dist3(float ax, float ay, float az, float bx, float by, float bz) {
    const float dx = ax - bx, dy = ay - by, dz = az - bz;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

static bool probeGroundAt(float x, float y, float fromZ, float& outZ) {
    alignas(16) float zBuf[4] = {};
    alignas(16) float nBuf[4] = {};
    Vector3 from{x, y, fromZ};
    if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(from, reinterpret_cast<Any>(zBuf), reinterpret_cast<Any>(nBuf)))
        return false;
    if (!std::isfinite(zBuf[0])) return false;
    outZ = zBuf[0];
    return true;
}

bool probeStreetGround(float x, float y, float storedZ, float& outZ) {
    // High probe matches the cookbook waypoint recipe and often hits a roof.
    // A second probe from just above the stored centre, and a third from below it,
    // find street-level ground. Prefer the lowest hit that sits near the stored z.
    float highZ = 0, midZ = 0, lowZ = 0;
    const bool highOk = probeGroundAt(x, y, 1000.f, highZ);
    const bool midOk = probeGroundAt(x, y, storedZ + 2.f, midZ);
    const bool lowOk = probeGroundAt(x, y, storedZ - 8.f, lowZ);

    float best = 0;
    bool have = false;
    auto consider = [&](bool ok, float z) {
        if (!ok) return;
        const float nearStored = std::fabs(z - storedZ);
        if (nearStored > 8.f) return;
        if (!have || z < best) {
            best = z;
            have = true;
        }
    };
    consider(highOk, highZ);
    consider(midOk, midZ);
    consider(lowOk, lowZ);
    if (have) {
        outZ = best;
        return true;
    }
    if (midOk) {
        outZ = midZ;
        return true;
    }
    if (lowOk) {
        outZ = lowZ;
        return true;
    }
    if (highOk) {
        outZ = highZ;
        return true;
    }
    return false;
}

SurveySample readSurveySample(const LocationDb&) {
    SurveySample s;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return s;
    Vector3 p = ENTITY::GET_ENTITY_COORDS(me, FALSE);
    s.x = p.x;
    s.y = p.y;
    s.z = p.z;

    const int interior = INTERIOR::GET_INTERIOR_FROM_ENTITY(me);
    if (interior) {
        alignas(16) float pos[4] = {};
        alignas(16) uint32_t nameBuf[4] = {};
        INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(interior, reinterpret_cast<Any>(pos), reinterpret_cast<Any>(nameBuf));
        s.interior = nameBuf[0];
        s.room = INTERIOR::GET_ROOM_KEY_FROM_ENTITY(me);
    }

    Hash robbery = _UNNAMED::VI_GET_ROBBERY_LOCATION_OF_PED(me, TRUE);
    if (!robbery) robbery = _UNNAMED::VI_GET_ROBBERY_LOCATION_NEAR_COORDS(p, 50.f, FALSE, FALSE);
    s.robbery = robbery;
    // Session 2 logged dist=7316.7 at Brian's Lockup, equal to the distance from
    // those coords to the origin, and dist=9640.4 at Kingpin Bowling, which is
    // not. NativeDB and the hash database do not give the struct field order.
    // Do not guess a layout: leave distance unknown.
    s.robberyDist = -1.f;
    s.valid = true;
    return s;
}

bool surveySampleChanged(const SurveySample& a, const SurveySample& b) {
    if (!a.valid || !b.valid) return true;
    if (dist3(a.x, a.y, a.z, b.x, b.y, b.z) > 1.f) return true;
    if (a.interior != b.interior || a.room != b.room || a.robbery != b.robbery) return true;
    return false;
}

void formatSurveyLine(char* out, unsigned cap, const SurveySample& s) {
    snprintf(out, cap,
             "debug robbery=0x%llx interior=0x%llx room=0x%llx coords=%.1f,%.1f,%.1f faction=0x0 mission=0 event=0 match=none decision=vanilla reason=survey dist=%.1f kind=none attack=unknown dead=0",
             static_cast<unsigned long long>(s.robbery), static_cast<unsigned long long>(s.interior),
             static_cast<unsigned long long>(s.room), s.x, s.y, s.z, s.robberyDist);
}

SurveyTeleportBlock surveyTeleportBlockReason(bool surveyOn, bool locationsLoaded, bool missionFlag) {
    if (!surveyOn) return SurveyTeleportBlock::SurveyOff;
    if (!locationsLoaded) return SurveyTeleportBlock::NoLocations;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!me.valid()) return SurveyTeleportBlock::NoPlayer;
    VhFlow flow{};
    const BOOL flowOk = getFlowState(&flow);
    const bool mission = missionFlag || (flowOk && !flow.ticking) || AUDIO::VI_IS_CUTSCENE_ACTIVE() == TRUE ||
                         SCRIPT::DOES_SCRIPT_WITH_NAME_HASH_EXIST(0xC0FFEE00);
    if (!flowOk || mission) return SurveyTeleportBlock::Mission;
    if (PLAYER::GET_PLAYER_WANTED_LEVEL(me) > 0) return SurveyTeleportBlock::Wanted;
    if (PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE)) return SurveyTeleportBlock::Vehicle;
    return SurveyTeleportBlock::None;
}

bool nextSurveySpot(const LocationDb& db, int& cycleIndex, SurveyTeleportTarget& out) {
    int n = 0;
    const char* const* ids = surveySpotIds(n);
    if (n <= 0) return false;
    for (int step = 0; step < n; step++) {
        const int i = (cycleIndex + step) % n;
        const Location* loc = findById(db, ids[i]);
        if (!loc || !loc->hasSurveyCentre) continue;
        cycleIndex = (i + 1) % n;
        out.id = ids[i];
        out.x = loc->surveyX;
        out.y = loc->surveyY;
        out.z = loc->surveyZ;
        return true;
    }
    return false;
}
