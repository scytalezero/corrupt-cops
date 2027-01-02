#include "policy.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

bool Policy::trackingAny() const { return !tracked_.empty(); }

void Policy::reset() {
    starsBefore_ = 0;
    encounter_ = false;
    suppressing_ = false;
    stoodDown_ = false;
    notice_ = false;
    noticeShown_ = false;
    lastHostileMs_ = 0;
    spillExpired_ = false;
    brawlQuietMs_ = 0;
    brawlQuiet_ = false;
    brawlVanilla_ = false;
    tracked_.clear();
    statusLocation_ = "Unknown";
    statusImmunity_ = "Vanilla";
    debugLines_.clear();
    learnedNew_.clear();
    learnedSeen_.clear();
    noticeKind_ = "location";
}

void Policy::clearLearnedPending() {
    learnedNew_.clear();
    learnedSeen_.clear();
}

void Policy::noteLearned(uint64_t robbery, uint64_t interior, uint64_t room, const std::string& row) const {
    // All-zero keys, and a room key with no robbery or interior, are not learnable.
    // Existing design: a room key alone never promotes a row.
    if (!robbery && !interior) return;
    char line[160];
    snprintf(line, sizeof line, "learned robbery=0x%llx interior=0x%llx room=0x%llx row=%s",
             static_cast<unsigned long long>(robbery), static_cast<unsigned long long>(interior),
             static_cast<unsigned long long>(room), row.c_str());
    for (const std::string& seen : learnedSeen_)
        if (seen == line) return;
    learnedSeen_.push_back(line);
    learnedNew_.push_back(line);
}

bool Policy::categoryOn(const Location& loc, const Settings& s) const {
    if (loc.activity == "gang_hideout_raid") return s.hideouts;
    if (loc.activity == "drug_or_stash" || loc.activity == "criminal_business") return s.businesses;
    return false;
}

static const char* kindWord(TargetKind kind) {
    if (kind == TargetKind::Place) return "place";
    if (kind == TargetKind::Ped) return "ped";
    if (kind == TargetKind::Vehicle) return "vehicle";
    return "none";
}

static const char* attackWord(Attack attack) {
    if (attack == Attack::Unarmed) return "unarmed";
    if (attack == Attack::MeleeWeapon) return "melee";
    if (attack == Attack::Gun) return "gun";
    if (attack == Attack::Vehicle) return "vehicle";
    if (attack == Attack::Other) return "other";
    return "unknown";
}

static bool brawlAttack(Attack attack) {
    // Bryan 2027-01-02 18:02: an unknown or unreadable weapon group is immune.
    return attack == Attack::Unarmed || attack == Attack::MeleeWeapon || attack == Attack::Unknown;
}

static bool copBlocks(const Crime& c) {
    if (c.kind != TargetKind::Ped) return false;
    if (c.role == Role::Cop || c.role == Role::GuardLaw || c.copNative) return true;
    if (!c.copNativeOk && kCopNativeUnreadableStaysVanilla) return true;
    return false;
}

const Location* Policy::resolve(const Crime& c, const Settings& s, const LocationDb& db, bool& inCore, bool& inGrounds,
                                bool& inSpill, std::string& why) const {
    inCore = inGrounds = inSpill = false;
    if (!db.loaded) {
        why = "locations file missing or bad";
        return nullptr;
    }
    const Location* loc = nullptr;
    if (c.robbery) loc = findByRobbery(db, c.robbery);
    if (!loc && c.interior) loc = findByInterior(db, c.interior, c.room, c.roomKnown);
    // A live robbery hash or interior that hits any row wins, including a legit or public row.
    // Bounds never override that match. Bryan 2027-01-01: if hash and interior miss, a ped whose
    // known faction is on a verified criminal row's list, standing inside that row's bounds, may
    // resolve to that row. Position alone still grants nothing.
    if (loc && loc->klass != "criminal") {
        why = "legit or public match wins over criminal bounds";
        return loc;
    }
    bool gangAnywhereHit = false;
    // Bryan 2027-01-01: a listed gang member is star-free anywhere when the toggle is on.
    // Cop checks already ran in tick() before this resolve. 0x0 and unknown never match.
    if (!loc && s.gangAnywhere && c.kind == TargetKind::Ped && c.faction) {
        loc = findUnionRow(db, c.faction, s.hideouts, s.businesses, c.x, c.y, c.z);
        gangAnywhereHit = loc != nullptr;
    }
    if (!loc && c.kind == TargetKind::Ped && c.faction) {
        bool tie = false;
        loc = findByHolderBounds(db, c.faction, c.x, c.y, c.z, s.strictness != Strictness::Strict, tie);
        if (tie) {
            why = "overlapping criminal bounds at equal distance";
            return nullptr;
        }
    }
    // Session 5, Bryan: err toward no cops. A Place whose robbery hash and interior
    // match no row, standing inside a verified non-front criminal row's grounds,
    // resolves to that row. Fronts stay own-interior and own-room.
    bool learnedPlace = false;
    if (!loc && c.kind == TargetKind::Place) {
        bool tie = false;
        loc = findUnknownPlaceBounds(db, c.robbery, c.interior, c.x, c.y, c.z, s.strictness != Strictness::Strict, tie);
        if (tie) {
            why = "overlapping criminal bounds at equal distance";
            return nullptr;
        }
        learnedPlace = loc != nullptr;
    }
    if (!loc) {
        why = "no data-file match for the identified target";
        return nullptr;
    }
    if (loc->core.set) inCore = inSphere(loc->core, c.x, c.y, c.z);
    if (loc->grounds.set) inGrounds = inSphere(loc->grounds, c.x, c.y, c.z);
    const Sphere& edge = loc->grounds.set ? loc->grounds : loc->core;
    if (edge.set) {
        const float past = distToSphereEdge(edge, c.x, c.y, c.z);
        inSpill = past > 0 && past <= static_cast<float>(s.spilloverM);
        if (s.strictness == Strictness::Strict) {
            inSpill = false;
            inGrounds = false;
        }
        if (!gangAnywhereHit && loc->core.set && !inCore && !inGrounds && !inSpill) {
            why = "target is outside the location bounds";
            return loc;
        }
        if (!gangAnywhereHit && loc->core.set && s.strictness == Strictness::Strict && !inCore) {
            why = "Strict: only the core bounds count";
            return loc;
        }
    }
    if (gangAnywhereHit) {
        inCore = inGrounds = true;
        inSpill = false;
    }
    // Front override covers only this entry's own bounds, interior and room.
    // A gang-anywhere ped match skips the front zone; the target is the member, not the till.
    if (loc->illegalOperation && !gangAnywhereHit) {
        if (loc->hasInterior && c.interior && loc->interior != c.interior) {
            why = "front override does not cover a shared interior or neighbour";
            return nullptr;
        }
        if (loc->hasRoom && (!c.roomKnown || loc->room != c.room)) {
            why = "front override covers only this entry's own room";
            return nullptr;
        }
        if (loc->core.set && !inCore && !(s.strictness != Strictness::Strict && (inGrounds || inSpill))) {
            why = "front override covers only this entry's own bounds";
            return nullptr;
        }
    }
    why = "matched " + loc->id;
    if (learnedPlace) noteLearned(c.robbery, c.interior, c.room, loc->id);
    return loc;
}

void Policy::track(const Crime& c, bool brawl, bool civilian) {
    if (c.kind != TargetKind::Ped || !c.pedId) return;
    for (Tracked& t : tracked_) {
        if (t.pedId != c.pedId) continue;
        t.vanished = t.vanished || c.vanished;
        t.dead = t.dead || c.dead;
        t.unreadable = t.unreadable || c.unreadable;
        t.x = c.x;
        t.y = c.y;
        t.z = c.z;
        t.brawl = t.brawl || brawl;
        t.civilianAtSite = t.civilianAtSite || civilian;
        return;
    }
    Tracked t;
    t.pedId = c.pedId;
    t.brawl = brawl;
    t.civilianAtSite = civilian;
    t.vanished = c.vanished;
    t.dead = c.dead;
    t.unreadable = c.unreadable;
    t.x = c.x;
    t.y = c.y;
    t.z = c.z;
    tracked_.push_back(t);
}

static bool legitSignal(const Crime& c, const LocationDb& db, const Location*& loc) {
    loc = nullptr;
    if (c.robbery) loc = findByRobbery(db, c.robbery);
    if (!loc && c.interior) loc = findByInterior(db, c.interior, c.room, c.roomKnown);
    if (loc && loc->klass != "criminal") return true;
    if (c.playerProperty || c.looseCache) return true;
    return false;
}

Decision Policy::tick(const World& world, const Settings& settings, const LocationDb& db) {
    Decision d;
    debugLines_.clear();
    learnedNew_.clear();
    d.standDown = true;
    d.immune = false;
    d.holdSuppression = false;

    auto logDecision = [&](const Crime* c, const char* matched, const std::string& why) {
        if (!settings.debug) return;
        char line[512];
        snprintf(line, sizeof line,
                 "debug robbery=0x%llx interior=0x%llx room=0x%llx coords=%.1f,%.1f,%.1f faction=0x%llx mission=%d event=%d match=%s decision=%s reason=%s kind=%s attack=%s dead=%d",
                 c ? static_cast<unsigned long long>(c->robbery) : 0ull,
                 c ? static_cast<unsigned long long>(c->interior) : 0ull,
                 c ? static_cast<unsigned long long>(c->room) : 0ull, c ? c->x : world.playerX, c ? c->y : world.playerY,
                 c ? c->z : world.playerZ, c ? static_cast<unsigned long long>(c->faction) : 0ull, world.mission ? 1 : 0,
                 world.randomEvent ? 1 : 0, matched, "deciding", why.c_str(), c ? kindWord(c->kind) : "none",
                 c ? attackWord(c->attack) : "unknown", c && c->dead ? 1 : 0);
        debugLines_.push_back(line);
    };

    if (!settings.enabled) {
        reset();
        d.reason = "master switch off";
        statusImmunity_ = "Off";
        logDecision(nullptr, "none", d.reason);
        return d;
    }
    // Missing locations cannot confirm a legit key. Stand down rather than hide a shop robbery.
    if (!db.loaded) {
        reset();
        d.reason = "locations file missing or bad";
        statusImmunity_ = "Vanilla: " + d.reason;
        logDecision(nullptr, "none", d.reason);
        return d;
    }
    if (!world.authoredReadable || world.mission || world.randomEvent) {
        reset();
        d.reason = !world.authoredReadable ? "mission or random-event state unreadable"
                                           : (world.mission ? "story mission" : "scripted random event");
        statusImmunity_ = "Vanilla: " + d.reason;
        logDecision(nullptr, "none", d.reason);
        return d;
    }
    if (world.playerDead) {
        reset();
        d.reason = "player died or was arrested";
        logDecision(nullptr, "none", d.reason);
        return d;
    }

    if (!encounter_ && !world.crimes.empty()) {
        encounter_ = true;
        starsBefore_ = world.stars;
        stoodDown_ = false;
        if (tracked_.empty()) brawlVanilla_ = false;
    }

    bool anyCrime = !world.crimes.empty();
    bool sawVanilla = false;
    std::string lastWhy = "no crime";
    const Location* lastLoc = nullptr;
    noticeKind_ = world.inLock ? "lock" : "location";

    for (const Crime& c : world.crimes) {
        // Confirmed cop victim always brings stars, including inside a lock.
        if (copBlocks(c)) {
            sawVanilla = true;
            lastWhy = "attacking police is vanilla";
            logDecision(&c, "none", lastWhy);
            continue;
        }
        const Location* legitLoc = nullptr;
        if (legitSignal(c, db, legitLoc)) {
            sawVanilla = true;
            lastLoc = legitLoc;
            lastWhy = c.playerProperty ? "player property stays vanilla"
                                       : (c.looseCache ? "loose cache stays vanilla" : "legit or public match");
            logDecision(&c, legitLoc ? legitLoc->id.c_str() : "none", lastWhy);
            continue;
        }

        bool inCore = false, inGrounds = false, inSpill = false;
        std::string why;
        const Location* loc = resolve(c, settings, db, inCore, inGrounds, inSpill, why);
        lastLoc = loc;
        if (loc && loc->klass == "criminal") {
            noticeKind_ = world.inLock ? "lock" : "location";
            lastWhy = world.inLock ? "gang territory lock" : "target is criminal-owned";
            d.locationId = loc->id;
            d.locationClass = loc->klass;
            d.activity = loc->activity;
            d.targetClass = "criminal";
        } else if (c.kind == TargetKind::Ped && inFactionUnion(db, c.faction)) {
            noticeKind_ = world.inLock ? "lock" : "gang";
            lastWhy = world.inLock ? "gang territory lock" : "listed gang member";
        } else if (c.kind == TargetKind::Ped && brawlAttack(c.attack) && !c.dead) {
            track(c, true, c.role == Role::Civilian);
            noticeKind_ = world.inLock ? "lock" : "brawl";
            lastWhy = world.inLock ? "gang territory lock" : "non-lethal brawl";
        } else {
            noticeKind_ = world.inLock ? "lock" : (c.kind == TargetKind::Ped && brawlAttack(c.attack) ? "brawl" : "location");
            lastWhy = world.inLock ? "gang territory lock" : "inverted default, no cop or legit signal";
        }
        logDecision(&c, loc ? loc->id.c_str() : "none", lastWhy);
    }

    auto stamp = [&](Decision& out) {
        const char* word = out.immune ? "immune" : "vanilla";
        for (std::string& line : debugLines_) {
            const size_t at = line.find("decision=deciding");
            if (at != std::string::npos) line.replace(at, 17, std::string("decision=") + word);
        }
        return out;
    };

    if (!anyCrime) {
        encounter_ = false;
        starsBefore_ = 0;
        suppressing_ = false;
        noticeShown_ = false;
        d.reason = "no active crime";
        d.standDown = true;
        brawlVanilla_ = false;
        statusImmunity_ = "Idle";
        if (lastLoc) statusLocation_ = lastLoc->id + ": " + lastLoc->klass;
        tracked_.clear();
        return stamp(d);
    }

    if (sawVanilla) {
        suppressing_ = false;
        stoodDown_ = true;
        d.immune = false;
        d.standDown = true;
        d.reason = lastWhy;
        statusImmunity_ = "Vanilla: " + lastWhy;
        if (lastLoc) statusLocation_ = lastLoc->id + ": " + lastLoc->klass;
        else statusLocation_ = "Unknown";
        encounter_ = false;
        starsBefore_ = 0;
        return stamp(d);
    }

    if (starsBefore_ > 0 && !world.attributionOk) {
        suppressing_ = false;
        stoodDown_ = true;
        d.reason = "stars_before > 0 and the increase cannot be attributed";
        d.standDown = true;
        statusImmunity_ = "Vanilla: held stars, attribution failed";
        logDecision(world.crimes.empty() ? nullptr : &world.crimes[0], lastLoc ? lastLoc->id.c_str() : "none", d.reason);
        encounter_ = false;
        starsBefore_ = 0;
        return stamp(d);
    }

    d.immune = true;
    d.standDown = false;
    d.holdSuppression = true;
    d.reason = lastWhy;
    suppressing_ = true;
    if (!noticeShown_) notice_ = true;
    statusImmunity_ = "Immune: " + lastWhy;
    if (lastLoc) statusLocation_ = lastLoc->id + ": Criminal (" + lastLoc->activity + ")";
    else if (world.inLock) statusLocation_ = "Gang territory";
    return stamp(d);
}
