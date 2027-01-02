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
IMPORT=tools/import_survey_log.py
PRESENCE=corrupt-cops/src/presence.cpp
BACKUP="$(mktemp -d)"
cp "$PLUGIN" "$BACKUP/plugin.cpp"
cp "$POLICY" "$BACKUP/policy.cpp"
cp "$LOCATIONS" "$BACKUP/locations.cpp"
cp "$IMPORT" "$BACKUP/import_survey_log.py"
cp "$PRESENCE" "$BACKUP/presence.cpp"
cp data/locations.json "$BACKUP/locations.json"
cp tools/validate_locations.py "$BACKUP/validate_locations.py"

restore() {
  cp "$BACKUP/plugin.cpp" "$PLUGIN"
  cp "$BACKUP/policy.cpp" "$POLICY"
  cp "$BACKUP/locations.cpp" "$LOCATIONS"
  cp "$BACKUP/import_survey_log.py" "$IMPORT"
  cp "$BACKUP/presence.cpp" "$PRESENCE"
  cp "$BACKUP/locations.json" data/locations.json
  cp "$BACKUP/validate_locations.py" tools/validate_locations.py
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
  killer="$(rg -n '^FAIL|doesn.t compile' "$BACKUP/out.txt" | head -3 | tr '\n' ';')"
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

# c: unknown role becomes Holder. After classifyPed, the first
# "return Role::Unknown" is classifyRole; that Holder never reaches the
# crime, so the mutation must hit classifyPed's own unknown return.
restore
replace "$PLUGIN" \
  '            return Role::Civilian;
    }
    return Role::Unknown;
}' \
  '            return Role::Civilian;
    }
    return Role::Holder;
}'
run_tests || true
report c "unknown role returns Role::Holder"

# d: any ped at a matched location counts as holder
restore
replace "$POLICY" \
  '        const bool holder = loc && c.kind == TargetKind::Ped &&
                            (listedHolder(*loc, c.faction) || (settings.gangAnywhere && inFactionUnion(db, c.faction)));' \
  '        const bool holder = loc && c.kind == TargetKind::Ped;'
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
  'if (c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {' \
  'if (false && c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {'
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

# m: cop native unreadable fails closed
restore
replace "$POLICY" \
  '    if (!c.copNativeOk && kCopNativeUnreadableStaysVanilla) return true;' \
  '    if (!c.copNativeOk) return true;'
run_tests || true
report m "cop native unreadable fails closed"

# n: cop native true treated as eligible
restore
replace "$PLUGIN" \
  '    if (pedCopNative(ped)) return Role::Cop;' \
  '    if (pedCopNative(ped)) return Role::Civilian;'
replace "$POLICY" \
  '    if (c.role == Role::Cop || c.role == Role::GuardLaw || c.copNative) return true;' \
  '    if (c.role == Role::Cop || c.role == Role::GuardLaw) return true;'
run_tests || true
report n "cop native true treated as eligible"

# o: brawl death made immune
restore
replace "$POLICY" \
  '        if (c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {' \
  '        if (false && c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {'
replace "$POLICY" '        if (t.dead) {' '        if (false && t.dead) {'
run_tests || true
report o "brawl death made immune"

# p: weapon fight made immune
restore
replace "$POLICY" \
  '        const bool brawlOn = settings.brawls && c.kind == TargetKind::Ped && brawlAttack(c.attack) &&' \
  '        const bool brawlOn = settings.brawls && c.kind == TargetKind::Ped &&'
run_tests || true
report p "weapon fight made immune"

# q: vehicle hit made immune
restore
replace "$POLICY" \
  '        if (c.attack == Attack::Gun || c.attack == Attack::Vehicle || c.attack == Attack::Other)' \
  '        if (false && (c.attack == Attack::Gun || c.attack == Attack::Vehicle || c.attack == Attack::Other))'
replace "$POLICY" \
  '        const bool brawlOn = settings.brawls && c.kind == TargetKind::Ped && brawlAttack(c.attack) &&' \
  '        const bool brawlOn = settings.brawls && c.kind == TargetKind::Ped && (brawlAttack(c.attack) || c.attack == Attack::Vehicle) &&'
run_tests || true
report q "vehicle hit made immune"

# r: theft during brawl made immune
restore
replace "$POLICY" '    if (theft && brawlHeld) {' '    if (false && theft && brawlHeld) {'
run_tests || true
report r "theft during brawl made immune"

# s: legit-shop robbery made immune
restore
replace "$POLICY" \
  '        if (siteOk && inside && (place || holder || vehicle)) {' \
  '        if (c.kind == TargetKind::Place || (siteOk && inside && (place || holder || vehicle))) {'
run_tests || true
report s "legit-shop robbery made immune"

# t: drop the Cop/GuardLaw role check so a false cop native can override a law role
restore
replace "$POLICY" \
  '    if (c.role == Role::Cop || c.role == Role::GuardLaw || c.copNative) return true;' \
  '    if (c.copNative) return true;'
run_tests || true
report t "drop Cop/GuardLaw role check on brawls"

# u: count survey lines instead of distinct spot-check places
restore
replace "$IMPORT" \
  '    allowed = len(checked) >= 2 and not failed' \
  '    allowed = len(proposals) >= 2 and not failed'
if python3 tools/test_import_survey_log.py >"$BACKUP/import.txt" 2>&1; then
  echo "SURVIVED  u  count lines instead of distinct places"
  survived=$((survived + 1))
else
  echo "KILLED    u  count lines instead of distinct places"
  echo "          $(tr '\n' ' ' < "$BACKUP/import.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# v: phantom filter widened to drop every faction=0x0 entry
restore
replace "$POLICY" \
  '        const bool phantom = placeWithoutEvidence(c);' \
  '        const bool phantom = c.faction == 0 || placeWithoutEvidence(c);'
run_tests || true
report v "phantom filter widened to drop all faction=0x0 entries"

# w: phantom filter removed
restore
replace "$POLICY" \
  '        if (phantom && brawlContext) {' \
  '        if (false && phantom && brawlContext) {'
replace "$POLICY" \
  '        if (c.theft && !((phantom || unknownInteriorBrawl) && brawlContext)) theft = true;' \
  '        if (c.theft) theft = true;'
run_tests || true
report w "phantom filter removed"

# x: spot-check still fails on a wrong interior candidate
restore
replace "$IMPORT" \
  '    return bool(item.get("coords_agree"))' \
  '    logged = item.get("logged") or {}
    interior = logged.get("interior_name_hash")
    if interior and norm_hash(interior) not in candidate_hashes(row, "interior_name_hash"):
        return False
    return bool(item.get("coords_agree"))'
if python3 tools/test_import_survey_log.py >"$BACKUP/import.txt" 2>&1; then
  echo "SURVIVED  x  spot-check fails on a wrong interior candidate"
  survived=$((survived + 1))
else
  echo "KILLED    x  spot-check fails on a wrong interior candidate"
  echo "          $(tr '\n' ' ' < "$BACKUP/import.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# y: drop the faction check on a bounds match
restore
replace "$LOCATIONS" \
  '        if (!listedHolder(loc, faction)) continue;' \
  '        if (false && !listedHolder(loc, faction)) continue;'
run_tests || true
report y "drop the faction check on bounds match"

# z: drop the verification check so unverified bounds load
restore
replace "$LOCATIONS" \
  '        const bool verified = verification && verification->isStr() && verification->s == "verified";' \
  '        const bool verified = verification || true;'
run_tests || true
report z "drop the verification check"

# aa: drop the bounds radius check
restore
replace "$LOCATIONS" \
  '        const bool inside = inSphere(loc.core, x, y, z) || (grounds && inSphere(loc.grounds, x, y, z));' \
  '        const bool inside = true;'
run_tests || true
report aa "drop the bounds radius check"

# ab: drop legit-wins precedence so criminal bounds override a legit hash or interior
restore
replace "$POLICY" \
  '    if (loc && loc->klass != "criminal") {
        why = "legit or public match wins over criminal bounds";
        return loc;
    }' \
  '    if (loc && loc->klass != "criminal") {
        loc = nullptr;
    }'
run_tests || true
report ab "drop legit-wins precedence"

# ac: a compound grounds radius over the 250 m cap must fail the validator
restore
python3 - <<'PY'
import json
from pathlib import Path
p = Path("data/locations.json")
data = json.loads(p.read_text())
for row in data["locations"]:
    if row["id"] == "brooks_boatworks":
        row["bounds"]["grounds"]["radius"] = 260.0
        row["radius_source"]["grounds_m"] = 260.0
p.write_text(json.dumps(data, indent=2) + "\n")
PY
if python3 tools/validate_locations.py >"$BACKUP/validate.txt" 2>&1; then
  echo "SURVIVED  ac  compound radius over 250 m"
  survived=$((survived + 1))
else
  echo "KILLED    ac  compound radius over 250 m"
  echo "          $(tr '\n' ' ' < "$BACKUP/validate.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# ad: Place resolves without a live key
restore
replace "$LOCATIONS" \
  '    if (!hash) return nullptr;
    for (const Location& loc : db.rows)
        if (loc.hasRobbery && loc.robbery == hash) return &loc;
    return nullptr;' \
  '    if (!hash) return nullptr;
    for (const Location& loc : db.rows)
        if (loc.hasRobbery && loc.robbery == hash) return &loc;
    for (const Location& loc : db.rows)
        if (loc.klass == "criminal") return &loc;
    return nullptr;'
run_tests || true
report ad "Place resolves without a live key"

# ae: room_optional ignored, room always required
restore
replace "$LOCATIONS" \
  '        if (loc.roomOptional && !loc.illegalOperation) {' \
  '        if (false && loc.roomOptional && !loc.illegalOperation) {'
run_tests || true
report ae "room_optional ignored"

# af: room_optional applied to all rows, including fronts
restore
replace "$LOCATIONS" \
  '                if (loc.illegalOperation) loc.roomOptional = false;' \
  '                loc.roomOptional = true;'
replace "$LOCATIONS" \
  '        if (loc.roomOptional && !loc.illegalOperation) {' \
  '        if (loc.roomOptional || true) {'
run_tests || true
report af "room_optional applied to all rows"

# ag: legit-robbery Place resolves criminal
restore
replace "$POLICY" \
  '    if (loc && loc->klass != "criminal") {
        why = "legit or public match wins over criminal bounds";
        return loc;
    }' \
  '    if (loc && loc->klass != "criminal") {
        loc = nullptr;
    }'
replace "$PLUGIN" \
  '        if (!loc && c.interior) loc = findByInterior(g_db, c.interior, c.room, c.roomKnown);' \
  '        if (!loc && c.interior) loc = findByInterior(g_db, c.interior, c.room, c.roomKnown);
        if (loc && loc->klass != "criminal") loc = findById(g_db, "kingpin_bowling");'
run_tests || true
report ag "legit-robbery Place resolves criminal"

# ah: cop-in-tick no longer vetoes
restore
replace "$POLICY" \
  '        if (copBlocks(c)) {' \
  '        if (false && copBlocks(c)) {'
run_tests || true
report ah "cop-in-tick no longer vetoes"

# ai: room_optional applied to a front in the seed
restore
python3 - <<'PY'
import json
from pathlib import Path
p = Path("data/locations.json")
data = json.loads(p.read_text())
for row in data["locations"]:
    if row["id"] == "exotic_animals_front":
        row["match"]["room_optional"] = True
p.write_text(json.dumps(data, indent=2) + "\n")
PY
if python3 tools/validate_locations.py >"$BACKUP/validate.txt" 2>&1; then
  echo "SURVIVED  ai  room_optional applied to a front"
  survived=$((survived + 1))
else
  echo "KILLED    ai  room_optional applied to a front"
  echo "          $(tr '\n' ' ' < "$BACKUP/validate.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# aj: non-front grounds under the 75 m floor
restore
python3 - <<'PY'
import json
from pathlib import Path
p = Path("data/locations.json")
data = json.loads(p.read_text())
for row in data["locations"]:
    if row["id"] == "brians_lockup":
        row["bounds"]["grounds"]["radius"] = 50.0
        row["radius_source"]["grounds_m"] = 50.0
p.write_text(json.dumps(data, indent=2) + "\n")
PY
if python3 tools/validate_locations.py >"$BACKUP/validate.txt" 2>&1; then
  echo "SURVIVED  aj  non-front grounds under 75 m"
  survived=$((survived + 1))
else
  echo "KILLED    aj  non-front grounds under 75 m"
  echo "          $(tr '\n' ' ' < "$BACKUP/validate.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# ak: drop cop-before-faction ordering
restore
replace "$POLICY" \
  '        if (copBlocks(c)) {' \
  '        if (copBlocks(c) && !inFactionUnion(db, c.faction)) {'
run_tests || true
report ak "drop cop-before-faction ordering"

# al: allow 0x0 into the union
restore
replace "$LOCATIONS" \
  '            if (!h) continue;  // 0x0 never enters the union' \
  '            if (false && !h) continue;'
replace "$LOCATIONS" \
  '    db.loaded = true;' \
  '    db.factionUnion.push_back(0);
    db.loaded = true;'
replace "$LOCATIONS" \
  '    if (!faction) return false;  // union lookup rejects 0x0' \
  '    if (false && !faction) return false;  // union lookup rejects 0x0'
replace "$LOCATIONS" \
  '    if (!faction || !inFactionUnion(db, faction)) return nullptr;' \
  '    if (!inFactionUnion(db, faction)) return nullptr;'
replace "$LOCATIONS" \
  '        if (loc.klass != "criminal" || !listedHolder(loc, faction)) continue;' \
  '        if (loc.klass != "criminal" || (faction && !listedHolder(loc, faction))) continue;'
replace "$POLICY" \
  '    if (!loc && s.gangAnywhere && c.kind == TargetKind::Ped && c.faction) {' \
  '    if (!loc && s.gangAnywhere && c.kind == TargetKind::Ped) {'
replace "$POLICY" \
  '                            (listedHolder(*loc, c.faction) || (settings.gangAnywhere && inFactionUnion(db, c.faction)));' \
  '                            (listedHolder(*loc, c.faction) || settings.gangAnywhere);'
run_tests || true
report al "allow 0x0 into union"

# ao: drop the once-per-encounter notice latch
restore
replace "$POLICY" \
  '    if (!noticeShown_) notice_ = true;' \
  '    notice_ = true;'
replace "$POLICY" \
  '        noticeShown_ = false;' \
  '        noticeShown_ = false;
        notice_ = false;'
run_tests || true
report ao "drop once-per-encounter notice latch"

# ap: drop the 60 s feedback cooldown
restore
replace "$PLUGIN" \
  '    if (feedbackCooling(feedback, nowMs)) return;' \
  '    if (false && feedbackCooling(feedback, nowMs)) return;'
run_tests || true
report ap "drop 60 s feedback cooldown"

# am: ignore the gang-anywhere toggle
restore
replace "$POLICY" \
  '    if (!loc && s.gangAnywhere && c.kind == TargetKind::Ped && c.faction) {' \
  '    if (!loc && c.kind == TargetKind::Ped && c.faction) {'
run_tests || true
report am "ignore gang-anywhere toggle"

# an: drop civilian-kill veto
restore
replace "$POLICY" \
  '        if (c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {' \
  '        if (false && c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {'
replace "$POLICY" '        if (t.dead) {' '        if (false && t.dead) {'
run_tests || true
report an "drop civilian-kill veto"

# aq: unknown Place inside criminal bounds stays unmatched
restore
replace "$POLICY" \
  '        loc = findUnknownPlaceBounds(db, c.robbery, c.interior, c.x, c.y, c.z, s.strictness != Strictness::Strict, tie);' \
  '        loc = nullptr;'
replace "$PLUGIN" \
  '            loc = findUnknownPlaceBounds(g_db, c.robbery, c.interior, c.x, c.y, c.z, true, tie);' \
  '            loc = nullptr;'
run_tests || true
report aq "drop unknown Place bounds fallback"

# ar: unknown Place resolves to a front
restore
replace "$LOCATIONS" \
  '        if (loc.klass != "criminal" || loc.illegalOperation) continue;' \
  '        if (loc.klass != "criminal") continue;'
replace "$LOCATIONS" \
  '    if (insideFrontBounds(db, x, y, z, grounds)) return nullptr;' \
  '    if (false && insideFrontBounds(db, x, y, z, grounds)) return nullptr;'
run_tests || true
report ar "unknown Place resolves to a front"

# as: neighbour bounds cover a front Place
restore
replace "$LOCATIONS" \
  '    if (insideFrontBounds(db, x, y, z, grounds)) return nullptr;' \
  '    if (false && insideFrontBounds(db, x, y, z, grounds)) return nullptr;'
run_tests || true
report as "neighbour bounds cover a front Place"

# at: union label keeps the first same-faction row
restore
replace "$LOCATIONS" \
  '        if (catOn && policyAllows(loc) && (!bestOn || d + 0.05f < bestOnD)) {' \
  '        if (catOn && policyAllows(loc) && !bestOn) {'
run_tests || true
report at "union label keeps the first same-faction row"

# au: learned keys promote after one sighting
restore
replace "$IMPORT" \
  '        elif sightings < 2:' \
  '        elif sightings < 1:'
if python3 tools/test_import_survey_log.py >"$BACKUP/import.txt" 2>&1; then
  echo "SURVIVED  au  learned keys promote after one sighting"
  survived=$((survived + 1))
else
  echo "KILLED    au  learned keys promote after one sighting"
  echo "          $(tr '\n' ' ' < "$BACKUP/import.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# av: learned log repeats every tick
restore
replace "$POLICY" \
  '    for (const std::string& seen : learnedSeen_)
        if (seen == line) return;
    learnedSeen_.push_back(line);
    learnedNew_.push_back(line);' \
  '    learnedNew_.push_back(line);'
run_tests || true
report av "learned log repeats every tick"

# aw: keyless faction-0 brawl target still vetoes
restore
replace "$POLICY" \
  '            const bool brawlPed = c.kind == TargetKind::Ped && brawlAttack(c.attack);
            const bool bumped = c.kind == TargetKind::Vehicle;
            if (brawlPed || bumped) {' \
  '            const bool brawlPed = false;
            const bool bumped = false;
            if (brawlPed || bumped) {'
run_tests || true
report aw "keyless faction-0 brawl target still vetoes"

# ax: unknown interior during a brawl still vetoes
restore
replace "$POLICY" \
  '            unknownInteriorBrawl = !inside && !tie;' \
  '            unknownInteriorBrawl = false;'
run_tests || true
report ax "unknown interior during a brawl still vetoes"

# ay: death during a brawl made immune
restore
replace "$POLICY" \
  '        if (c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {' \
  '        if (false && c.dead && (c.role == Role::Civilian || c.role == Role::GuardNpc || c.role == Role::Unknown)) {'
replace "$POLICY" '        if (t.dead) {' '        if (false && t.dead) {'
run_tests || true
report ay "death during a brawl made immune"

# az: bat counted as a gun
restore
replace "$PLUGIN" \
  '    if (group == kGroupMelee) return Attack::MeleeWeapon;' \
  '    if (group == kGroupMelee) return Attack::Gun;'
run_tests || true
report az "bat counted as a gun"

# ba: pistol counted as melee
restore
replace "$PLUGIN" \
  '    if (firearmGroup(group)) return Attack::Gun;' \
  '    if (firearmGroup(group)) return Attack::MeleeWeapon;'
run_tests || true
report ba "pistol counted as melee"

# bb: unknown weapon group fails closed
restore
replace "$POLICY" \
  '    return attack == Attack::Unarmed || attack == Attack::MeleeWeapon || attack == Attack::Unknown;' \
  '    return attack == Attack::Unarmed || attack == Attack::MeleeWeapon;'
run_tests || true
report bb "unknown weapon group fails closed"

# bc: throwable treated as melee
restore
replace "$PLUGIN" \
  '    if (group == kGroupThrown) return Attack::Other;' \
  '    if (group == kGroupThrown) return Attack::MeleeWeapon;'
run_tests || true
report bc "throwable treated as melee"

# bd: ignore Cop/GuardLaw role when the cop native is unreadable
restore
replace "$POLICY" \
  '    if (c.role == Role::Cop || c.role == Role::GuardLaw || c.copNative) return true;' \
  '    if ((c.copNativeOk && (c.role == Role::Cop || c.role == Role::GuardLaw)) || c.copNative) return true;'
run_tests || true
report bd "ignore law role when cop native is unreadable"

# be: unreadable loot state fails closed
restore
replace "$POLICY" \
  '            lastWhy = c.stateReadable ? "looting a knocked-out ped" : "loot state unreadable, allowed";' \
  '            if (!c.stateReadable) { sawVanilla = true; allImmune = false; lastWhy = "loot state unreadable"; logDecision(&c, "none", lastWhy); continue; }
            lastWhy = "looting a knocked-out ped";'
run_tests || true
report be "unreadable loot state fails closed"

# bf: known firearm counted as a brawl
restore
replace "$PLUGIN" \
  '    if (firearmGroup(group)) return Attack::Gun;' \
  '    if (firearmGroup(group)) return Attack::Unknown;'
run_tests || true
report bf "known firearm counted as a brawl"

# bg: Place-only legit key loses to the nearest criminal row
restore
replace "$POLICY" \
  '    if (loc && loc->klass != "criminal") {' \
  '    if (loc && loc->klass != "criminal" && c.kind != TargetKind::Place) {'
replace "$LOCATIONS" \
  '    if (liveRobberyKnown(db, robbery) || liveInteriorKnown(db, interior)) return nullptr;' \
  '    if (false && (liveRobberyKnown(db, robbery) || liveInteriorKnown(db, interior))) return nullptr;'
run_tests || true
report bg "Place-only legit key loses to nearest row"

# bh: unknown Place bounds keep the first overlapping row
restore
replace "$LOCATIONS" \
  '        if (!best || d + 0.05f < bestD) {' \
  '        if (!best) {'
replace "$LOCATIONS" \
  '    if (tie) return nullptr;' \
  '    if (false && tie) return nullptr;'
run_tests || true
report bh "unknown Place bounds keep the first overlapping row"

# bi: loot ignores the brawl toggle
restore
replace "$POLICY" \
  '            if (!settings.brawls) {' \
  '            if (false && !settings.brawls) {'
run_tests || true
report bi "loot ignores the brawl toggle"

# bj: learned promotion drops the foreign-hash check
restore
replace "$IMPORT" \
  '            rejected = learned_hash_rejections(data, item["row"], proposal["learned"])' \
  '            rejected = []'
replace "$IMPORT" \
  '        if learned_hash_rejections(data, str(item.get("id") or ""), learned_keys):' \
  '        if False and learned_hash_rejections(data, str(item.get("id") or ""), learned_keys):'
if python3 tools/test_import_survey_log.py >"$BACKUP/import.txt" 2>&1; then
  echo "SURVIVED  bj  learned promotion drops the foreign-hash check"
  survived=$((survived + 1))
else
  echo "KILLED    bj  learned promotion drops the foreign-hash check"
  echo "          $(tr '\n' ' ' < "$BACKUP/import.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# bk: all-zero learned keys still log
restore
replace "$POLICY" \
  '    if (!robbery && !interior) return;' \
  '    if (false && !robbery && !interior) return;'
run_tests || true
report bk "all-zero learned keys still log"

# bl: importer accepts all-zero learned keys
restore
replace "$IMPORT" \
  '    return robbery == 0 and interior == 0' \
  '    return False'
if python3 tools/test_import_survey_log.py >"$BACKUP/import.txt" 2>&1; then
  echo "SURVIVED  bl  importer accepts all-zero learned keys"
  survived=$((survived + 1))
else
  echo "KILLED    bl  importer accepts all-zero learned keys"
  echo "          $(tr '\n' ' ' < "$BACKUP/import.txt" | head -c 200)"
  killed=$((killed + 1))
fi

# bm: cop with a gang faction counted as gang
restore
replace "corrupt-cops/src/presence.cpp" \
  '        const bool listed = !cop && inFactionUnion(db, faction);' \
  '        const bool listed = inFactionUnion(db, faction);'
run_tests || true
report bm "cop with a gang faction counted as gang"

# bn: player counted in the presence total
restore
replace "corrupt-cops/src/presence.cpp" \
  '        if (!ped.valid() || (me.valid() && ped == me)) continue;' \
  '        if (!ped.valid()) continue;'
run_tests || true
report bn "player counted in the presence total"

# bo: gangpct divides by zero
restore
replace "corrupt-cops/src/presence.cpp" \
  '    if (total <= 0) return 0;' \
  '    if (total <= 0) return 1;'
run_tests || true
report bo "gangpct is 1 when total is 0"

# bp: presence logs while the toggle is off
restore
replace "corrupt-cops/src/presence.cpp" \
  '    if (!settings.enabled || !settings.presenceLog || !settings.debug) {' \
  '    if (!settings.enabled || !settings.debug) {'
run_tests || true
report bp "presence logs while the toggle is off"

# bq: combat stays on the 2 s cadence
restore
replace "corrupt-cops/src/presence.cpp" \
  '    const uint32_t interval = (combat || bodies) ? kCombatScanMs : kIdleScanMs;' \
  '    const uint32_t interval = kIdleScanMs;'
run_tests || true
report bq "combat stays on the 2 s cadence"

# br: death line drops the listed flag
restore
replace "corrupt-cops/src/presence.cpp" \
  '             static_cast<unsigned long long>(t.faction), t.listed ? 1 : 0, t.cop ? 1 : 0, t.dist, nextSeq());
    logPresence(buf);
}

static void logDespawn' \
  '             static_cast<unsigned long long>(t.faction), 0, t.cop ? 1 : 0, t.dist, nextSeq());
    logPresence(buf);
}

static void logDespawn'
run_tests || true
report br "death line drops the listed flag"

# bs: dead peds skipped by the probe
restore
replace "corrupt-cops/src/presence.cpp" \
  '        if (!ENTITY::DOES_ENTITY_EXIST(ped)) continue;' \
  '        if (!ENTITY::DOES_ENTITY_EXIST(ped) || PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || ENTITY::IS_ENTITY_DEAD(ped)) continue;'
run_tests || true
report bs "dead peds skipped by the probe"

# bt: presence probe changes a street brawl decision
restore
replace "$PLUGIN" \
  '    if (applyDecision(d, w)) showFeedback(d, w.nowMs);' \
  '    if (settings.presenceLog && settings.debug && d.immune) { d.immune = false; d.holdSuppression = false; }
    if (applyDecision(d, w)) showFeedback(d, w.nowMs);'
run_tests || true
report bt "presence probe changes a street brawl decision"

# bu: wanted change is not logged
restore
replace "corrupt-cops/src/presence.cpp" \
  '    if (g_lastWanted >= 0 && stars != g_lastWanted) {' \
  '    if (false && g_lastWanted >= 0 && stars != g_lastWanted) {'
run_tests || true
report bu "wanted change is not logged"

# bv: body lines never repeat
restore
replace "corrupt-cops/src/presence.cpp" \
  '            (t.lastBodyLogMs == 0 || nowMs - t.lastBodyLogMs >= kBodyMs)) {' \
  '            (t.lastBodyLogMs == 0)) {'
run_tests || true
report bv "body lines never repeat"

# bw: unreadable body reads still say readable=1
restore
replace "corrupt-cops/src/presence.cpp" \
  '             static_cast<unsigned long long>(t.faction), static_cast<unsigned long long>(t.rel), t.readable ? 1 : 0, ageS,' \
  '             static_cast<unsigned long long>(t.faction), static_cast<unsigned long long>(t.rel), 1, ageS,'
run_tests || true
report bw "unreadable body reads still say readable=1"

# bx: presence line drops relationship counts
restore
replace "corrupt-cops/src/presence.cpp" \
  '        const int wrote = snprintf(line + used, sizeof line - static_cast<size_t>(used), " rel 0x%llx:%d",' \
  '        const int wrote = snprintf(line + used, sizeof line - static_cast<size_t>(used), " relx 0x%llx:%d",'
run_tests || true
report bx "presence line drops relationship counts"

# by: unmatched robbery event is not logged
restore
replace "corrupt-cops/src/presence.cpp" \
  '    if (robbery && keysChanged) logPlaceEvent("robbery", robbery, interior, room, db);' \
  '    if (false && robbery && keysChanged) logPlaceEvent("robbery", robbery, interior, room, db);'
run_tests || true
report by "unmatched robbery event is not logged"

# bz: tracking cap fill is not logged
restore
replace "corrupt-cops/src/presence.cpp" \
  'static void logCapOnce() {
    if (g_capTold) return;' \
  'static void logCapOnce() {
    if (true || g_capTold) return;'
run_tests || true
report bz "tracking cap fill is not logged"

restore
echo "killed $killed  survived $survived"
if [[ "$survived" -ne 0 ]]; then exit 1; fi
