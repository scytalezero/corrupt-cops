#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Sphere {
    bool set = false;
    float x = 0, y = 0, z = 0, radius = 0;
};

struct Location {
    std::string id;
    std::string klass;
    std::string category;
    std::string activity;
    std::string reason;
    bool illegalOperation = false;
    std::vector<uint64_t> faction;
    bool factionSourced = false;
    Sphere core;
    Sphere grounds;
    std::vector<uint64_t> vehicles;
    bool hasRobbery = false;
    uint64_t robbery = 0;
    bool hasInterior = false;
    uint64_t interior = 0;
    bool hasRoom = false;
    uint64_t room = 0;
    // Bryan 2027-01-01: interior alone may match a non-front criminal row.
    // Fronts keep own-room. The flag has no effect without a live interior.
    bool roomOptional = false;
    // Stored centre for survey teleport. Loaded even when the row is unverified.
    // Never used to grant immunity.
    bool hasSurveyCentre = false;
    float surveyX = 0, surveyY = 0, surveyZ = 0;
};

struct LocationDb {
    bool loaded = false;
    std::string error;
    std::vector<Location> rows;
    std::vector<std::string> log;
    // Union of sourced factions on verified criminal rows. Built once at load.
    // 0 is never stored. Unknown faction never matches.
    std::vector<uint64_t> factionUnion;
};

bool approvedActivity(const std::string& activity);
const char* categoryForActivity(const std::string& activity);

// Loads locations.json text. A missing or bad file leaves loaded=false (vanilla).
LocationDb loadLocationsText(const std::string& text);
LocationDb loadLocationsFile(const std::string& path);

const Location* findByRobbery(const LocationDb& db, uint64_t hash);
const Location* findByInterior(const LocationDb& db, uint64_t interior, uint64_t room, bool roomKnown);
const Location* findByBounds(const LocationDb& db, float x, float y, float z, bool grounds);
// True when any loaded row, legit or criminal, carries this live robbery or interior key.
bool liveRobberyKnown(const LocationDb& db, uint64_t hash);
bool liveInteriorKnown(const LocationDb& db, uint64_t interior);
bool insideFrontBounds(const LocationDb& db, float x, float y, float z, bool grounds);
// Session 5: a Place whose robbery hash and interior match no row, standing inside a
// verified non-front criminal row's bounds, resolves to the nearest such centre.
// Fronts stay own-interior and own-room. A neighbour never covers a front's Place.
// A known legit robbery or interior always wins and is handled before this call.
const Location* findUnknownPlaceBounds(const LocationDb& db, uint64_t robbery, uint64_t interior, float x, float y,
                                       float z, bool grounds, bool& tie);
// Bryan 2027-01-01: a listed gang holder inside that row's verified bounds may resolve the row.
// Unknown or 0 faction never matches. Overlap keeps only rows whose faction list matches; nearest
// centre wins; equal distance is a tie and returns nullptr.
const Location* findByHolderBounds(const LocationDb& db, uint64_t faction, float x, float y, float z, bool grounds,
                                   bool& tie);
const Location* findById(const LocationDb& db, const char* id);
bool inSphere(const Sphere& s, float x, float y, float z);
float distToSphereEdge(const Sphere& s, float x, float y, float z);
bool listedHolder(const Location& loc, uint64_t faction);
bool inFactionUnion(const LocationDb& db, uint64_t faction);
const Location* findUnionRow(const LocationDb& db, uint64_t faction, bool hideouts, bool businesses, float x, float y,
                             float z);
bool listedVehicle(const Location& loc, uint64_t id);
bool frontOverrideOk(const Location& loc);
bool policyAllows(const Location& loc);
