#include "locations.h"

#include "json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

bool approvedActivity(const std::string& activity) {
    return activity == "gang_hideout_raid" || activity == "drug_or_stash" || activity == "criminal_business";
}

const char* categoryForActivity(const std::string& activity) {
    if (activity == "gang_hideout_raid") return "hideout";
    if (activity == "drug_or_stash" || activity == "criminal_business") return "criminal_business";
    return "";
}

static bool parseHash(const Json* v, bool& has, uint64_t& out) {
    has = false;
    out = 0;
    if (!v || v->isNull()) return true;  // a null matcher never matches
    if (v->isNum()) {
        has = true;
        out = static_cast<uint64_t>(v->n);
        return true;
    }
    if (!v->isStr() || v->s.empty()) return true;
    const char* s = v->s.c_str();
    char* end = nullptr;
    out = std::strtoull(s, &end, 0);
    if (end == s) return true;
    has = true;
    return true;
}

static bool parseSphere(const Json* v, Sphere& out) {
    out = Sphere{};
    if (!v || v->isNull() || !v->isObj()) return true;
    const Json* x = v->get("x");
    const Json* y = v->get("y");
    const Json* z = v->get("z");
    const Json* r = v->get("radius");
    if (!x || !y || !z || !r || !x->isNum() || !y->isNum() || !z->isNum() || !r->isNum()) return true;
    out.set = true;
    out.x = static_cast<float>(x->n);
    out.y = static_cast<float>(y->n);
    out.z = static_cast<float>(z->n);
    out.radius = static_cast<float>(r->n);
    return true;
}

static void parseHashList(const Json* v, std::vector<uint64_t>& out) {
    out.clear();
    if (!v || !v->isArr()) return;
    for (const Json& item : v->a) {
        bool has = false;
        uint64_t h = 0;
        parseHash(&item, has, h);
        if (has) out.push_back(h);
    }
}

static std::string readAll(const std::string& path, bool& ok) {
    ok = false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream ss;
    ss << in.rdbuf();
    ok = true;
    return ss.str();
}

LocationDb loadLocationsText(const std::string& text) {
    LocationDb db;
    Json root;
    std::string err;
    if (!parseJson(text, root, err) || !root.isObj()) {
        db.error = err.empty() ? "locations.json is not an object" : err;
        db.log.push_back("locations.json unreadable: " + db.error + "; staying vanilla");
        return db;
    }
    const Json* ver = root.get("schema_version");
    if (!ver || !ver->isNum() || static_cast<int>(ver->n) != 1) {
        db.error = "schema_version is missing or newer than 1";
        db.log.push_back(db.error + "; staying vanilla");
        return db;
    }
    const Json* rows = root.get("locations");
    if (!rows || !rows->isArr()) {
        db.error = "locations is missing";
        db.log.push_back(db.error + "; staying vanilla");
        return db;
    }
    for (const Json& row : rows->a) {
        if (!row.isObj()) {
            db.log.push_back("ignored a locations row that is not an object");
            continue;
        }
        Location loc;
        const Json* id = row.get("id");
        if (!id || !id->isStr() || id->s.empty()) {
            db.log.push_back("ignored a locations row with no id");
            continue;
        }
        loc.id = id->s;
        const Json* klass = row.get("class");
        if (klass && klass->isStr()) loc.klass = klass->s;
        const Json* cat = row.get("category");
        if (cat && cat->isStr()) loc.category = cat->s;
        const Json* act = row.get("activity_type");
        if (act && act->isStr()) loc.activity = act->s;
        const Json* reason = row.get("reason");
        if (reason && reason->isStr()) loc.reason = reason->s;

        // Design: a malformed illegal_operation (not a real JSON boolean) counts as false.
        const Json* flag = row.get("illegal_operation");
        loc.illegalOperation = flag && flag->isBool() && flag->b;
        if (flag && !flag->isBool() && !flag->isNull())
            db.log.push_back(loc.id + ": illegal_operation is not a boolean; counted as false");

        // true without a non-empty reason is rejected: the row is ignored.
        if (loc.illegalOperation) {
            bool blank = true;
            for (char c : loc.reason)
                if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
                    blank = false;
                    break;
                }
            if (loc.reason.empty() || blank) {
                db.log.push_back(loc.id + ": illegal_operation true without a reason; row rejected");
                continue;
            }
        }

        parseHashList(row.get("faction"), loc.faction);
        parseHashList(row.get("vehicles"), loc.vehicles);
        const Json* factionSource = row.get("faction_source");
        if (factionSource && factionSource->isObj()) {
            const Json* status = factionSource->get("status");
            loc.factionSourced = status && status->isStr() && (status->s == "confirmed" || status->s == "source-only");
        }
        // Survey teleport may use the stored centre of an unverified row.
        // Immunity still ignores those bounds until verification is verified.
        const Json* bounds = row.get("bounds");
        if (bounds && bounds->isObj()) {
            Sphere survey;
            parseSphere(bounds->get("core"), survey);
            if (survey.set) {
                loc.hasSurveyCentre = true;
                loc.surveyX = survey.x;
                loc.surveyY = survey.y;
                loc.surveyZ = survey.z;
            }
        }
        // One gate: unverified rows never load live match hashes or bounds.
        // candidate_keys are never read into the matcher.
        const Json* verification = row.get("verification");
        const bool verified = verification && verification->isStr() && verification->s == "verified";
        const Json* candidates = row.get("candidate_keys");
        if (candidates && candidates->isObj())
            db.log.push_back(loc.id + ": candidate_keys ignored by the matcher");
        if (!verified) {
            db.log.push_back(loc.id + ": unverified; match hashes and bounds ignored");
        } else {
            if (bounds && bounds->isObj()) {
                parseSphere(bounds->get("core"), loc.core);
                parseSphere(bounds->get("grounds"), loc.grounds);
            }
            const Json* match = row.get("match");
            if (match && match->isObj()) {
                parseHash(match->get("robbery_location_hash"), loc.hasRobbery, loc.robbery);
                parseHash(match->get("interior_name_hash"), loc.hasInterior, loc.interior);
                parseHash(match->get("room_key"), loc.hasRoom, loc.room);
                const Json* roomOpt = match->get("room_optional");
                loc.roomOptional = roomOpt && roomOpt->isBool() && roomOpt->b;
                // Fronts share buildings with legit tills: never match by interior alone.
                if (loc.illegalOperation) loc.roomOptional = false;
            }
            if (candidates && candidates->isObj()) {
                const Json* confirmed = candidates->get("confirmed");
                const bool keysConfirmed = confirmed && confirmed->isBool() && confirmed->b;
                if (!keysConfirmed && (loc.hasRobbery || loc.hasInterior || loc.hasRoom)) {
                    loc.hasRobbery = loc.hasInterior = loc.hasRoom = false;
                    loc.robbery = loc.interior = loc.room = 0;
                    db.log.push_back(loc.id + ": unconfirmed candidate_keys; live match hashes ignored");
                }
            }
        }
        db.rows.push_back(std::move(loc));
    }
    db.factionUnion.clear();
    for (const Location& loc : db.rows) {
        if (loc.klass != "criminal" || !loc.factionSourced) continue;
        for (uint64_t h : loc.faction) {
            if (!h) continue;  // 0x0 never enters the union
            bool seen = false;
            for (uint64_t have : db.factionUnion)
                if (have == h) seen = true;
            if (!seen) db.factionUnion.push_back(h);
        }
    }
    db.loaded = true;
    char line[96];
    snprintf(line, sizeof line, "loaded %d location rows", static_cast<int>(db.rows.size()));
    db.log.push_back(line);
    snprintf(line, sizeof line, "faction union %d hashes", static_cast<int>(db.factionUnion.size()));
    db.log.push_back(line);
    return db;
}

LocationDb loadLocationsFile(const std::string& path) {
    bool ok = false;
    const std::string text = readAll(path, ok);
    if (!ok) {
        LocationDb db;
        db.error = "missing " + path;
        db.log.push_back("locations.json missing; staying vanilla");
        return db;
    }
    return loadLocationsText(text);
}

const Location* findByRobbery(const LocationDb& db, uint64_t hash) {
    if (!hash) return nullptr;
    for (const Location& loc : db.rows)
        if (loc.hasRobbery && loc.robbery == hash) return &loc;
    return nullptr;
}

bool liveRobberyKnown(const LocationDb& db, uint64_t hash) {
    return findByRobbery(db, hash) != nullptr;
}

bool liveInteriorKnown(const LocationDb& db, uint64_t interior) {
    if (!interior) return false;
    for (const Location& loc : db.rows)
        if (loc.hasInterior && loc.interior == interior) return true;
    return false;
}

bool insideFrontBounds(const LocationDb& db, float x, float y, float z, bool grounds) {
    for (const Location& loc : db.rows) {
        if (!loc.illegalOperation) continue;
        if (inSphere(loc.core, x, y, z)) return true;
        if (grounds && inSphere(loc.grounds, x, y, z)) return true;
    }
    return false;
}

const Location* findById(const LocationDb& db, const char* id) {
    if (!id || !id[0]) return nullptr;
    for (const Location& loc : db.rows)
        if (loc.id == id) return &loc;
    return nullptr;
}

const Location* findByInterior(const LocationDb& db, uint64_t interior, uint64_t room, bool roomKnown) {
    if (!interior) return nullptr;
    const Location* exact = nullptr;
    const Location* optional = nullptr;
    const Location* loose = nullptr;
    for (const Location& loc : db.rows) {
        if (!loc.hasInterior || loc.interior != interior) continue;
        if (loc.hasRoom && roomKnown && loc.room == room) {
            exact = &loc;
            break;
        }
        // Bryan 2027-01-01: a non-front criminal row may match by interior alone.
        if (loc.roomOptional && !loc.illegalOperation) {
            if (!optional) optional = &loc;
            continue;
        }
        if (loc.hasRoom) continue;  // a room-keyed row never covers a shared interior
        if (!loose) loose = &loc;
    }
    if (exact) return exact;
    if (optional) return optional;
    return loose;
}

bool inSphere(const Sphere& s, float x, float y, float z) {
    if (!s.set) return false;
    const float dx = x - s.x, dy = y - s.y, dz = z - s.z;
    return dx * dx + dy * dy + dz * dz <= s.radius * s.radius;
}

float distToSphereEdge(const Sphere& s, float x, float y, float z) {
    if (!s.set) return 1e9f;
    const float dx = x - s.x, dy = y - s.y, dz = z - s.z;
    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    return d - s.radius;
}

const Location* findByBounds(const LocationDb& db, float x, float y, float z, bool grounds) {
    for (const Location& loc : db.rows) {
        if (inSphere(loc.core, x, y, z)) return &loc;
        if (grounds && inSphere(loc.grounds, x, y, z)) return &loc;
    }
    return nullptr;
}

static float centreDistance(const Location& loc, float x, float y, float z) {
    const Sphere& s = loc.core.set ? loc.core : loc.grounds;
    if (!s.set) return 1e9f;
    const float dx = x - s.x, dy = y - s.y, dz = z - s.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

const Location* findUnknownPlaceBounds(const LocationDb& db, uint64_t robbery, uint64_t interior, float x, float y,
                                       float z, bool grounds, bool& tie) {
    tie = false;
    if (liveRobberyKnown(db, robbery) || liveInteriorKnown(db, interior)) return nullptr;
    // A front's Place stays own-interior and own-room. A neighbour's larger circle
    // must not cover that Place, even when the front itself cannot match by bounds.
    if (insideFrontBounds(db, x, y, z, grounds)) return nullptr;
    const Location* best = nullptr;
    float bestD = 1e9f;
    for (const Location& loc : db.rows) {
        if (loc.klass != "criminal" || loc.illegalOperation) continue;
        const bool inside = inSphere(loc.core, x, y, z) || (grounds && inSphere(loc.grounds, x, y, z));
        if (!inside) continue;
        const float d = centreDistance(loc, x, y, z);
        if (!best || d + 0.05f < bestD) {
            best = &loc;
            bestD = d;
            tie = false;
        } else if (d <= bestD + 0.05f && bestD <= d + 0.05f) {
            tie = true;
        }
    }
    if (tie) return nullptr;
    return best;
}

const Location* findByHolderBounds(const LocationDb& db, uint64_t faction, float x, float y, float z, bool grounds,
                                   bool& tie) {
    tie = false;
    if (!faction) return nullptr;
    const Location* best = nullptr;
    float bestD = 1e9f;
    for (const Location& loc : db.rows) {
        if (loc.klass != "criminal") continue;
        if (!listedHolder(loc, faction)) continue;
        const bool inside = inSphere(loc.core, x, y, z) || (grounds && inSphere(loc.grounds, x, y, z));
        if (!inside) continue;
        const float d = centreDistance(loc, x, y, z);
        if (!best || d + 0.05f < bestD) {
            best = &loc;
            bestD = d;
            tie = false;
        } else if (d <= bestD + 0.05f && bestD <= d + 0.05f) {
            tie = true;
        }
    }
    if (tie) return nullptr;
    return best;
}

bool listedHolder(const Location& loc, uint64_t faction) {
    if (!faction) return false;
    for (uint64_t h : loc.faction)
        if (h == faction) return true;
    return false;
}

bool inFactionUnion(const LocationDb& db, uint64_t faction) {
    if (!faction) return false;  // union lookup rejects 0x0
    for (uint64_t h : db.factionUnion)
        if (h == faction) return true;
    return false;
}

const Location* findUnionRow(const LocationDb& db, uint64_t faction, bool hideouts, bool businesses, float x, float y,
                             float z) {
    if (!faction || !inFactionUnion(db, faction)) return nullptr;
    const Location* bestOn = nullptr;
    const Location* fallback = nullptr;
    float bestOnD = 1e9f;
    float fallbackD = 1e9f;
    for (const Location& loc : db.rows) {
        if (loc.klass != "criminal" || !listedHolder(loc, faction)) continue;
        const float d = centreDistance(loc, x, y, z);
        if (!fallback || d + 0.05f < fallbackD) {
            fallback = &loc;
            fallbackD = d;
        }
        const bool catOn = (loc.activity == "gang_hideout_raid" && hideouts) ||
                           ((loc.activity == "drug_or_stash" || loc.activity == "criminal_business") && businesses);
        if (catOn && policyAllows(loc) && (!bestOn || d + 0.05f < bestOnD)) {
            bestOn = &loc;
            bestOnD = d;
        }
    }
    return bestOn ? bestOn : fallback;
}

bool listedVehicle(const Location& loc, uint64_t id) {
    if (!id) return false;
    for (uint64_t h : loc.vehicles)
        if (h == id) return true;
    return false;
}

bool frontOverrideOk(const Location& loc) {
    if (!loc.illegalOperation) return true;  // not a front row
    if (loc.klass != "criminal") return false;
    if (!approvedActivity(loc.activity)) return false;
    if (loc.reason.find("Illegal Operation") == std::string::npos) return false;
    return true;
}

bool policyAllows(const Location& loc) {
    if (loc.klass != "criminal") return false;
    if (!approvedActivity(loc.activity)) return false;
    const char* want = categoryForActivity(loc.activity);
    if (!want[0] || loc.category != want) return false;
    if (loc.illegalOperation && !frontOverrideOk(loc)) return false;
    return true;
}
