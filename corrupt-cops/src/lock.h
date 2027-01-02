#pragma once
#include "locations.h"
#include "policy.h"
#include "types.h"

#include <cstdint>
#include <vector>

typedef void (*LockLogFn)(const char* text);

void lockSetLogger(LockLogFn fn);
void lockReset();
void lockOnJump();

// Session-only gang-territory locks. Evaluated on arrival. Never persisted.
void tickLocks(const Settings& settings, const LocationDb& db, uint32_t nowMs,
               const std::vector<uint64_t>& lawHashes);

bool playerInLock(float x, float y, float z, int& lockId);
bool lockNoticePending();
void markLockNoticeShown();
int lockNoticeId();
bool lockIsCivFaction(uint64_t hash);
bool lockIsAnimal(Ped ped, uint64_t faction, uint64_t rel);
