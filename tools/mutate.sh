#!/usr/bin/env bash
# Apply Forseti's hard-rule mutations one at a time, rebuild, and require a failing test.
# Mutated sources are restored after every case. Nothing mutated is left in the tree.
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
export PATH="/usr/lib/wine:${PATH:-}"
export WINEDEBUG=-all

PLUGIN=corrupt-cops/src/plugin.cpp
POLICY=corrupt-cops/src/policy.cpp
LOCATIONS=corrupt-cops/src/locations.cpp
BACKUP="$(mktemp -d)"
cp "$PLUGIN" "$BACKUP/plugin.cpp"
cp "$POLICY" "$BACKUP/policy.cpp"
cp "$LOCATIONS" "$BACKUP/locations.cpp"

restore() {
  cp "$BACKUP/plugin.cpp" "$PLUGIN"
  cp "$BACKUP/policy.cpp" "$POLICY"
  cp "$BACKUP/locations.cpp" "$LOCATIONS"
}
trap restore EXIT

replace() {
  local file="$1" old="$2" new="$3"
  python3 - "$file" "$old" "$new" <<'PY'
import pathlib, sys
path, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
text = pathlib.Path(path).read_text()
if old not in text:
    raise SystemExit(f"mutation text not found in {path}: {old}")
pathlib.Path(path).write_text(text.replace(old, new, 1))
PY
}

run_tests() {
  python3 tools/build.py corrupt-cops >"$BACKUP/out.txt" 2>&1
}

killed=0
survived=0
report() {
  local id="$1" name="$2"
  local killer
  killer="$(rg -n '^FAIL' "$BACKUP/out.txt" | head -3 | tr '\n' ';')"
  if [[ -z "$killer" ]]; then
    echo "SURVIVED  $id  $name"
    survived=$((survived + 1))
  else
    echo "KILLED    $id  $name"
    echo "          $killer"
    killed=$((killed + 1))
  fi
}

echo "baseline"
restore
if ! run_tests; then
  echo "baseline failed; not mutating"
  tail -20 "$BACKUP/out.txt"
  exit 1
fi
echo "baseline ok"

# a1: drop the stars_before == 0 guard
restore
replace "$PLUGIN" \
  'if (now > w.stars && g_policy.starsBefore() == 0) {' \
  'if (now > w.stars) {'
run_tests || true
report a1 "remove stars_before == 0 guard"

# a2: clear whenever wanted is above 0
restore
replace "$PLUGIN" \
  'if (now > w.stars && g_policy.starsBefore() == 0) {' \
  'if (now > 0) {'
run_tests || true
report a2 "unconditional CLEAR when now > 0"

# b: latch stars_before on the first enabled tick and never recapture
restore
replace "$POLICY" \
  'if (!encounter_ && !world.crimes.empty()) {' \
  'if (!encounter_) {'
python3 - <<'PY'
from pathlib import Path
p = Path("corrupt-cops/src/policy.cpp")
text = p.read_text().replace("        encounter_ = false;\n        starsBefore_ = 0;\n", "")
p.write_text(text)
PY
run_tests || true
report b "do not recapture stars_before per encounter"

# c: unknown role becomes Holder
restore
replace "$PLUGIN" '    return Role::Unknown;' '    return Role::Holder;'
run_tests || true
report c "unknown role returns Role::Holder"

# d: any ped at a matched location counts as holder
restore
replace "$POLICY" \
  'const bool holder = loc && c.kind == TargetKind::Ped && listedHolder(*loc, c.faction);' \
  'const bool holder = loc && c.kind == TargetKind::Ped;'
run_tests || true
report d "drop listedHolder check"

# e: standing in a robbery location grants a place crime
restore
replace "$PLUGIN" \
  'if (robbery && (STREAMING::VI_IS_ROBBERY_LOCATION_ALARM_ACTIVE(robbery) || _UNNAMED::VI_DOES_PED_HAVE_ROBBER_COMPONENT(me))) {' \
  'if (robbery) {'
run_tests || true
report e "position-only place crime"

# f: melee combat on the player tracks every nearby ped
restore
replace "$PLUGIN" \
  'const bool damaged = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(ped, me, TRUE, TRUE);' \
  'const bool damaged = ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(ped, me, TRUE, TRUE) || PED::IS_PED_IN_MELEE_COMBAT(me);'
run_tests || true
report f "track every nearby ped during melee"

# g1: never release our own block
restore
replace "$PLUGIN" \
  '        MISC::VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(me, FALSE);' \
  '        (void)me;'
run_tests || true
report g1 "skip releasing our own block"

# g2: release a block we did not set
restore
replace "$PLUGIN" \
  '    if (g_weBlocked && me.valid()) {' \
  '    if (me.valid()) {'
run_tests || true
report g2 "release a pre-existing external block"

# h: theft during a brawl stays immune
restore
replace "$POLICY" '    if (theft && brawlHeld) {' '    if (false && theft && brawlHeld) {'
run_tests || true
report h "ignore theft during a brawl"

# i: civilian death does not force vanilla
restore
replace "$POLICY" \
  'if (c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc)) {' \
  'if (false && c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc)) {'
replace "$POLICY" '        if (t.dead) {' '        if (false && t.dead) {'
run_tests || true
report i "disable civilian death and tracked death"

# j: raw banned hash must fail the CI grep
restore
printf '\n// mutation j 0x11dc91e6d75b42d3\n' >> "$PLUGIN"
if grep -R -n -E -i 'SET_MAX_WANTED_LEVEL|SET_POLICE_IGNORE_PLAYER|0x11DC91E6D75B42D3|0x3CDC5451252F7504' corrupt-cops/src >/dev/null; then
  echo "KILLED    j  raw banned hash 0x11dc91e6d75b42d3"
  echo "          CI grep matched"
  killed=$((killed + 1))
else
  echo "SURVIVED  j  raw banned hash"
  survived=$((survived + 1))
fi

# k: disable the brawlVanilla_ latch
restore
replace "$POLICY" '        if (brawlOn && !brawlVanilla_) {' '        if (brawlOn) {'
run_tests || true
report k "disable brawlVanilla_ latch"

# l: bypass the verification gate
restore
replace "$LOCATIONS" \
  '        const bool verified = verification && verification->isStr() && verification->s == "verified";' \
  '        const bool verified = verification || true;'
run_tests || true
report l "bypass verification gate"

# m: unknown role treated as civilian
restore
replace "$PLUGIN" \
  '    return Role::Unknown;
}

static Role classifyPed(Ped ped) {' \
  '    return Role::Civilian;
}

static Role classifyPed(Ped ped) {'
run_tests || true
report m "unknown role treated as civilian"

# n: cop native treated as civilian
restore
replace "$PLUGIN" \
  '    if (pedCopNative(ped)) return Role::Cop;' \
  '    if (pedCopNative(ped)) return Role::Civilian;'
run_tests || true
report n "cop ped type treated as civilian"

restore
echo "killed $killed  survived $survived"
if [[ "$survived" -ne 0 ]]; then exit 1; fi
