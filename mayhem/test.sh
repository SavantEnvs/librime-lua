#!/usr/bin/env bash
#
# mayhem/test.sh — RUNS the functional self-test that mayhem/build.sh built (build/tests/selftest, project's
# normal flags): known Lua calls into the bindings, output diffed against mayhem/selftest.expected.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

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

runner=build/tests/selftest
if [ ! -x "$runner" ]; then echo "missing $runner: mayhem/build.sh did not build it" >&2; exit 2; fi

out=$("$runner" 2>/dev/null) || true
passed=0; failed=0
# one test per expected line: the line must appear in the output exactly as expected
while IFS= read -r want; do
  [ -n "$want" ] || continue
  if grep -qxF -- "$want" <<<"$out"; then passed=$((passed+1)); else failed=$((failed+1)); echo "FAIL: expected '$want'" >&2; fi
done < mayhem/selftest.expected
emit_ctrf "librime-lua-selftest" "$passed" "$failed"
