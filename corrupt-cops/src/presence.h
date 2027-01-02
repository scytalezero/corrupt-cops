#pragma once
#include "locations.h"
#include "policy.h"

#include <cstdint>
#include <vector>

typedef void (*PresenceLogFn)(const char* text);

void presenceSetLogger(PresenceLogFn fn);
void presenceReset();
void presenceOnJump();

// Read-only scan. Logs only. Never changes wanted, blocks, or policy decisions.
// Skips all work unless the master switch, Presence log, and Debug overlay are on.
void tickPresence(const Settings& settings, const LocationDb& db, uint32_t nowMs, bool forceEvent,
                  const std::vector<uint64_t>& lawHashes);
