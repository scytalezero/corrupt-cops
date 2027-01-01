#pragma once
#include "locations.h"

#include <cstdint>

struct SurveySample {
    float x = 0, y = 0, z = 0;
    uint64_t interior = 0;
    uint64_t room = 0;
    uint64_t robbery = 0;
    float robberyDist = -1.f;
    bool valid = false;
};

// Spot-check cycle: Brian's Lockup, Kingpin Bowling, then the optional others.
const char* const* surveySpotIds(int& count);

// Read-only natives. Script thread only.
SurveySample readSurveySample(const LocationDb& db);

bool surveySampleChanged(const SurveySample& a, const SurveySample& b);

void formatSurveyLine(char* out, unsigned cap, const SurveySample& s);

// Ground probe used by survey teleport. Prefers the lowest walkable hit near storedZ
// so a roof above the stored centre does not win. Returns false if no ground was found.
bool probeStreetGround(float x, float y, float storedZ, float& outZ);

enum class SurveyTeleportBlock { None, SurveyOff, NoLocations, MissingCentre, Mission, Vehicle, NoPlayer, Wanted };

struct SurveyTeleportTarget {
    const char* id = "";
    float x = 0, y = 0, z = 0;
};

SurveyTeleportBlock surveyTeleportBlockReason(bool surveyOn, bool locationsLoaded, bool missionFlag);
bool nextSurveySpot(const LocationDb& db, int& cycleIndex, SurveyTeleportTarget& out);
