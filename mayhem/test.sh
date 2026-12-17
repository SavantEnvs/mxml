#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# mxml's own suite: `testmxml` with no arguments runs upstream's unit tests
# (each prints "<title>: PASS" / "FAIL"), and `make test`'s file round-trips
# (load test.xml, save to stdout/string/fd, reload, compare byte-for-byte).
BIN="$SRC/mayhem/out/testmxml-test"
if [ ! -x "$BIN" ]; then
  echo "test.sh: $BIN missing — run mayhem/build.sh first" >&2
  emit_ctrf "testmxml" 0 1 0
  exit 1
fi

work="$(mktemp -d "${TMPDIR:-/tmp}/mxml-test.XXXXXX")"
trap 'rm -rf "$work"' EXIT
cp "$SRC/test.xml" "$work/test.xml"
cd "$work"

passed=0; failed=0
ok()   { echo "PASS: $1"; passed=$((passed + 1)); }
bad()  { echo "FAIL: $1"; failed=$((failed + 1)); }

# 1) Unit tests.
"$BIN" > unit.log 2>&1; rc=$?
up=$(grep -c ': PASS' unit.log || true)
uf=$(grep -c ': FAIL' unit.log || true)
echo "unit tests: $up passed, $uf failed (exit $rc)"
passed=$((passed + up)); failed=$((failed + uf))
if [ "$rc" -ne 0 ] || [ "$up" -lt 20 ]; then
  cat unit.log; bad "unit test run (exit $rc, $up PASS lines; expected >= 20)"
fi

# 2) File round-trips (upstream `make test`).
if "$BIN" test.xml temp1s.xml > temp1.xml 2>err1.log; then ok "load test.xml"; else cat err1.log; bad "load test.xml"; fi
if "$BIN" temp1.xml temp2s.xml > temp2.xml 2>err2.log; then ok "reload saved tree"; else cat err2.log; bad "reload saved tree"; fi
if [ -s temp1.xml ] && cmp temp1.xml temp2.xml; then ok "stdio round-trip is stable"; else bad "stdio round-trip is stable"; fi
if [ -s temp1.xml ] && cmp temp1.xml temp1s.xml; then ok "string save matches file save"; else bad "string save matches file save"; fi
if [ -f test.xmlfd ] && cmp test.xml test.xmlfd; then ok "fd save reproduces test.xml"; else bad "fd save reproduces test.xml"; fi
# Known-answer: the saved tree still carries the values testmxml checks.
if grep -q '>InputSlot<' temp1.xml && [ "$(grep -o '<choice>' temp1.xml | wc -l)" -eq "$(grep -o '<choice>' test.xml | wc -l)" ]; then ok "saved tree keeps known values"; else bad "saved tree keeps known values"; fi

emit_ctrf "testmxml" "$passed" "$failed" 0
