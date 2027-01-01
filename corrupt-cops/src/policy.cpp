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
}

bool Policy::categoryOn(const Location& loc, const Settings& s) const {
    if (loc.activity == "gang_hideout_raid") return s.hideouts;
    if (loc.activity == "drug_or_stash" || loc.activity == "criminal_business") return s.businesses;
    return false;
}

// Session 2: a Place entry at the player with no robbery hash, interior, property
// or cache flag is not independent evidence of a crime. The robber-component
// native only reports that the component exists, not that it is switched on.
static bool placeWithoutEvidence(const Crime& c) {
    return c.kind == TargetKind::Place && !c.robbery && !c.interior && !c.playerProperty && !c.looseCache;
}

static bool brawlEligible(const Crime& c, const Settings& s) {
    return s.brawls && c.kind == TargetKind::Ped && c.attack == Attack::Unarmed && c.copNativeOk && !c.copNative &&
           c.role != Role::Cop && c.role != Role::GuardLaw && !c.dead && !c.vanished && !c.unreadable;
}

static float dist3(float ax, float ay, float az, float bx, float by, float bz) {
    const float dx = ax - bx, dy = ay - by, dz = az - bz;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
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
        loc = findUnionRow(db, c.faction, s.hideouts, s.businesses);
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

Decision Policy::tick(const World& world, const Settings& settings, const LocationDb& db) {
    Decision d;
    debugLines_.clear();
    d.standDown = true;
    d.immune = false;
    d.holdSuppression = false;

    auto logDecision = [&](const Crime* c, const char* matched, const std::string& why) {
        if (!settings.debug) return;
        char line[512];
        snprintf(line, sizeof line,
                 "debug robbery=0x%llx interior=0x%llx room=0x%llx coords=%.1f,%.1f,%.1f faction=0x%llx mission=%d event=%d match=%s decision=%s reason=%s",
                 c ? static_cast<unsigned long long>(c->robbery) : 0ull,
                 c ? static_cast<unsigned long long>(c->interior) : 0ull,
                 c ? static_cast<unsigned long long>(c->room) : 0ull, c ? c->x : world.playerX, c ? c->y : world.playerY,
                 c ? c->z : world.playerZ, c ? static_cast<unsigned long long>(c->faction) : 0ull, world.mission ? 1 : 0,
                 world.randomEvent ? 1 : 0, matched, "deciding", why.c_str());
        debugLines_.push_back(line);
    };

    if (!settings.enabled) {
        reset();
        d.reason = "master switch off";
        statusImmunity_ = "Off";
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

    // Recapture stars_before only when an encounter starts from idle. Idle ticks must not latch 0.
    if (!encounter_ && !world.crimes.empty()) {
        encounter_ = true;
        starsBefore_ = world.stars;
        stoodDown_ = false;
        // Keep a vanished-victim latch until tracking ends. A later punch of
        // another victim must stay vanilla even after the vanished ped is gone.
        if (tracked_.empty()) brawlVanilla_ = false;
    }

    bool brawlContext = false;
    for (const Tracked& t : tracked_)
        if (t.brawl) brawlContext = true;
    for (const Crime& c : world.crimes)
        if (brawlEligible(c, settings)) brawlContext = true;

    bool anyCrime = !world.crimes.empty();
    bool allImmune = anyCrime;
    bool sawVanilla = false;
    bool sawBrawl = false;
    bool theft = false;
    std::string lastWhy = "no crime";
    const Location* lastLoc = nullptr;

    for (const Crime& c : world.crimes) {
        const bool phantom = placeWithoutEvidence(c);
        // A genuine theft carries a robbery hash, interior, alarm-backed place,
        // player-property or cache flag. Those still force vanilla.
        if (c.theft && !(phantom && brawlContext)) theft = true;
        if (phantom && brawlContext) {
            lastWhy = "place entry with no robbery or interior ignored during a brawl";
            logDecision(&c, "none", lastWhy);
            continue;
        }
        if (!c.identified) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = "target not identified";
            logDecision(&c, "none", lastWhy);
            continue;
        }
        if (!world.incidentCoordsOk) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = "incident coordinates failed";
            logDecision(&c, "none", lastWhy);
            continue;
        }
        if (c.playerProperty || c.looseCache) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = c.playerProperty ? "player property stays vanilla" : "loose cache stays vanilla";
            logDecision(&c, "none", lastWhy);
            continue;
        }
        // A cop or law role is always vanilla. A readable cop native of false does not override that.
        if (c.kind == TargetKind::Ped && (!c.copNativeOk || c.copNative || c.role == Role::Cop || c.role == Role::GuardLaw)) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = (!c.copNativeOk && c.role != Role::Cop && c.role != Role::GuardLaw) ? "cop native unreadable"
                                                                                       : "attacking police is vanilla";
            logDecision(&c, "none", lastWhy);
            continue;
        }
        // Bryan 2027-01-01: unknown role stays vanilla except a non-lethal fist fight
        // whose cop native was read and was false.
        const bool brawlUnknownOk = settings.brawls && c.kind == TargetKind::Ped && c.attack == Attack::Unarmed &&
                                    c.copNativeOk && !c.copNative && !c.dead;
        if (c.role == Role::Unknown && c.kind == TargetKind::Ped && !brawlUnknownOk) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = c.copNativeOk ? "NPC role unknown" : "cop native unreadable";
            logDecision(&c, "none", lastWhy);
            continue;
        }
        if (c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = "civilian killed";
            track(c, false, true);
            logDecision(&c, "none", lastWhy);
            continue;
        }
        if ((c.vanished || c.unreadable) && c.kind == TargetKind::Ped) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = "tracked victim vanished or unreadable";
            track(c, true, false);
            brawlVanilla_ = true;
            logDecision(&c, "none", lastWhy);
            continue;
        }

        bool inCore = false, inGrounds = false, inSpill = false;
        std::string why;
        const Location* loc = resolve(c, settings, db, inCore, inGrounds, inSpill, why);
        lastLoc = loc;
        const bool siteOk = loc && policyAllows(*loc) && categoryOn(*loc, settings) && frontOverrideOk(*loc);
        const bool inside = siteOk && (inCore || (settings.strictness != Strictness::Strict && inGrounds) ||
                                       (settings.strictness != Strictness::Strict && inSpill));
        const bool holder = loc && c.kind == TargetKind::Ped &&
                            (listedHolder(*loc, c.faction) || (settings.gangAnywhere && inFactionUnion(db, c.faction)));
        const bool place = loc && c.kind == TargetKind::Place;
        const bool vehicle = loc && c.kind == TargetKind::Vehicle && listedVehicle(*loc, c.vehicleId) &&
                             settings.strictness == Strictness::Loose;

        // Spillover grace: after the last hostile act, wait grace seconds.
        if (siteOk && inSpill && lastHostileMs_ && settings.graceS >= 0 &&
            world.nowMs - lastHostileMs_ >= static_cast<uint32_t>(settings.graceS) * 1000u) {
            spillExpired_ = true;
        }
        if (spillExpired_ && inSpill && !c.freshAttack) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = "spillover grace expired";
            logDecision(&c, loc ? loc->id.c_str() : "none", lastWhy);
            continue;
        }

        if (siteOk && inside && (place || holder || vehicle)) {
            if (c.freshAttack) {
                lastHostileMs_ = world.nowMs;
                spillExpired_ = false;
            }
            lastWhy = "target is criminal-owned";
            d.locationId = loc->id;
            d.locationClass = loc->klass;
            d.activity = loc->activity;
            d.targetClass = "criminal";
            logDecision(&c, loc->id.c_str(), lastWhy);
            continue;
        }

        // Q3: non-lethal harm to a civilian at an enabled criminal location stays immune.
        if (siteOk && inside && (c.role == Role::Civilian || c.role == Role::GuardNpc) && !c.dead) {
            track(c, false, true);
            lastWhy = "non-lethal civilian harm at a criminal location";
            d.locationId = loc->id;
            logDecision(&c, loc->id.c_str(), lastWhy);
            continue;
        }

        // Global brawl: unarmed fist-fight, victim survives, cop native read and false.
        // Bryan 2027-01-01: unknown role or relationship is eligible; only a true cop native excludes.
        const bool brawlOn = settings.brawls && c.kind == TargetKind::Ped && c.attack == Attack::Unarmed &&
                             c.copNativeOk && !c.copNative && c.role != Role::Cop && c.role != Role::GuardLaw;
        // Death is vanilla only through the civilian-death and tracked-death checks above.
        if (brawlOn && !brawlVanilla_) {
            track(c, true, false);
            sawBrawl = true;
            lastWhy = "non-lethal brawl";
            logDecision(&c, loc ? loc->id.c_str() : "none", lastWhy);
            continue;
        }

        sawVanilla = true;
        allImmune = false;
        lastWhy = why.empty() ? "vanilla target" : why;
        if (c.kind == TargetKind::Vehicle && !(loc && listedVehicle(*loc, c.vehicleId))) lastWhy = "unlisted vehicle";
        if (c.attack == Attack::MeleeWeapon || c.attack == Attack::Gun || c.attack == Attack::Vehicle)
            if (!(siteOk && inside && (place || holder))) lastWhy = "attack is not an unarmed brawl";
        logDecision(&c, loc ? loc->id.c_str() : "none", lastWhy);
    }

    // Update combat flags from current crimes.
    for (Tracked& t : tracked_) {
        t.inCombat = false;
        for (const Crime& c : world.crimes)
            if (c.pedId == t.pedId && !c.vanished && !c.dead) t.inCombat = true;
        for (const Crime& c : world.crimes) {
            if (c.pedId != t.pedId) continue;
            if (c.vanished || c.unreadable) {
                t.vanished = t.vanished || c.vanished;
                t.unreadable = t.unreadable || c.unreadable;
                brawlVanilla_ = true;
            }
            if (c.dead) t.dead = true;
        }
    }

    bool brawlHeld = sawBrawl;
    for (const Tracked& t : tracked_)
        if (t.brawl) brawlHeld = true;
    if (theft && brawlHeld) {
        sawVanilla = true;
        allImmune = false;
        lastWhy = "theft or robbery while brawl suppression is held";
    }

    for (const Tracked& t : tracked_) {
        if (t.dead) {
            sawVanilla = true;
            allImmune = false;
            lastWhy = "tracked victim died";
        }
        if (t.vanished || t.unreadable) {
            sawVanilla = true;
            allImmune = false;
            brawlVanilla_ = true;
            lastWhy = "vanished or unreadable victim before the encounter ends";
        }
    }
    // Drop vanished victims after they have forced vanilla. Later ticks rely on
    // brawlVanilla_ so a remaining victim cannot restore brawl immunity.
    tracked_.erase(std::remove_if(tracked_.begin(), tracked_.end(),
                                  [](const Tracked& t) { return t.vanished || t.unreadable; }),
                   tracked_.end());

    // Brawl encounter end: 60 s after out of combat with every tracked victim, or 50 m from all of them.
    if (!tracked_.empty()) {
        bool anyCombat = false;
        bool allFar = true;
        for (const Tracked& t : tracked_) {
            bool fighting = false;
            for (const Crime& c : world.crimes)
                if (c.pedId == t.pedId && c.inCombat && !c.dead && !c.vanished) fighting = true;
            if (fighting) anyCombat = true;
            if (dist3(world.playerX, world.playerY, world.playerZ, t.x, t.y, t.z) <= 50.f) allFar = false;
        }
        const bool quiet = !anyCombat || allFar;
        if (!quiet) {
            brawlQuiet_ = false;
        } else if (!brawlQuiet_) {
            brawlQuiet_ = true;
            brawlQuietMs_ = world.nowMs;
        } else if (world.nowMs - brawlQuietMs_ >= 60000u) {
            tracked_.clear();
            brawlQuiet_ = false;
            brawlVanilla_ = false;
        }
    }

    auto stamp = [&](Decision& out) {
        const char* word = out.immune ? "immune" : "vanilla";
        for (std::string& line : debugLines_) {
            const size_t at = line.find("decision=deciding");
            if (at != std::string::npos) line.replace(at, 17, std::string("decision=") + word);
        }
        return out;
    };

    if (!anyCrime && tracked_.empty()) {
        encounter_ = false;
        starsBefore_ = 0;
        suppressing_ = false;
        noticeShown_ = false;
        d.reason = "no active crime";
        d.standDown = true;
        brawlVanilla_ = false;
        statusImmunity_ = "Idle";
        if (lastLoc) statusLocation_ = lastLoc->id + ": " + lastLoc->klass;
        return stamp(d);
    }

    const bool immuneNow = allImmune && !sawVanilla && (anyCrime || !tracked_.empty());
    if (!immuneNow) {
        suppressing_ = false;
        stoodDown_ = stoodDown_ || sawVanilla;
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

    // Held stars: keep them. No new stars for the immune crime.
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
    // One notice per encounter. A vanilla tick that resets encounter_ must not re-arm it.
    if (!noticeShown_) notice_ = true;
    statusImmunity_ = "Immune: " + lastWhy;
    if (lastLoc) statusLocation_ = lastLoc->id + ": Criminal (" + lastLoc->activity + ")";
    return stamp(d);
}
