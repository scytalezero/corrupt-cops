#pragma once
#include "locations.h"

#include <cstdint>
#include <string>
#include <vector>

enum class Role { Unknown, Civilian, Cop, GuardNpc, GuardLaw, Holder };
enum class TargetKind { None, Place, Ped, Vehicle };
enum class Attack { Unknown, Unarmed, MeleeWeapon, Gun, Vehicle, Other };
enum class Strictness { Strict = 0, Normal = 1, Loose = 2 };

// Bryan 2027-01-02 18:03: "Unreadable cop status should fail open, no stars."
// If _IS_PED_A_COP cannot be read, treat the victim as not a cop.
// A native that reads true, or a Cop/GuardLaw role, still stays vanilla.
static constexpr bool kCopNativeUnreadableStaysVanilla = false;

struct Settings {
    bool enabled = false;
    bool hideouts = true;
    bool businesses = true;
    bool brawls = true;
    bool gangAnywhere = true;
    int spilloverM = 40;
    int graceS = 10;
    Strictness strictness = Strictness::Normal;
    int feedback = 1;  // 0 Off, 1 Notice, 2 Phone
    bool debug = false;
    bool survey = false;
    bool presenceLog = true;
};

struct Crime {
    bool identified = false;
    TargetKind kind = TargetKind::None;
    Role role = Role::Unknown;
    Attack attack = Attack::Unknown;
    bool dead = false;
    bool vanished = false;
    bool unreadable = false;
    bool theft = false;
    bool loot = false;
    bool stateReadable = true;
    bool knockedOut = false;
    bool freshAttack = true;
    bool inCombat = false;
    bool playerProperty = false;
    bool looseCache = false;
    uint64_t robbery = 0;
    uint64_t interior = 0;
    uint64_t room = 0;
    bool roomKnown = false;
    uint64_t faction = 0;
    uint64_t vehicleId = 0;
    float x = 0, y = 0, z = 0;
    int pedId = 0;
    bool copNativeOk = false;
    bool copNative = false;
};

struct World {
    bool mission = false;
    bool randomEvent = false;
    bool authoredReadable = true;
    bool incidentCoordsOk = true;
    bool attributionOk = true;
    int stars = 0;
    uint32_t nowMs = 0;
    float playerX = 0, playerY = 0, playerZ = 0;
    bool playerDead = false;
    bool inLock = false;
    int lockId = 0;
    std::vector<Crime> crimes;
};

struct Decision {
    bool immune = false;
    bool standDown = true;
    bool holdSuppression = false;
    std::string reason;
    std::string locationId;
    std::string locationClass;
    std::string activity;
    std::string targetClass;
};

struct Tracked {
    int pedId = 0;
    bool brawl = false;
    bool civilianAtSite = false;
    bool vanished = false;
    bool dead = false;
    bool unreadable = false;
    float x = 0, y = 0, z = 0;
    bool inCombat = false;
};

class Policy {
public:
    void reset();
    Decision tick(const World& world, const Settings& settings, const LocationDb& db);
    int starsBefore() const { return starsBefore_; }
    bool suppressing() const { return suppressing_; }
    const std::string& statusLocation() const { return statusLocation_; }
    const std::string& statusImmunity() const { return statusImmunity_; }
    const std::vector<std::string>& debugLines() const { return debugLines_; }
    const std::vector<std::string>& learnedLines() const { return learnedNew_; }
    bool encounterNotice() const { return notice_; }
    void clearNotice() { notice_ = false; }
    void markNoticeShown() { noticeShown_ = true; notice_ = false; }
    bool trackingAny() const;
    void clearLearnedPending();
    const char* noticeKind() const { return noticeKind_; }

private:
    int starsBefore_ = 0;
    bool encounter_ = false;
    bool suppressing_ = false;
    bool stoodDown_ = false;
    bool notice_ = false;
    bool noticeShown_ = false;
    uint32_t lastHostileMs_ = 0;
    bool spillExpired_ = false;
    uint32_t brawlQuietMs_ = 0;
    bool brawlQuiet_ = false;
    bool brawlVanilla_ = false;
    std::vector<Tracked> tracked_;
    std::string statusLocation_ = "Unknown";
    std::string statusImmunity_ = "Vanilla";
    const char* noticeKind_ = "location";
    std::vector<std::string> debugLines_;
    mutable std::vector<std::string> learnedSeen_;
    mutable std::vector<std::string> learnedNew_;
    void noteLearned(uint64_t robbery, uint64_t interior, uint64_t room, const std::string& row) const;

    const Location* resolve(const Crime& c, const Settings& s, const LocationDb& db, bool& inCore, bool& inGrounds,
                            bool& inSpill, std::string& why) const;
    bool categoryOn(const Location& loc, const Settings& s) const;
    void track(const Crime& c, bool brawl, bool civilian);
};
