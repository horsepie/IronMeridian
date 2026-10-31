#!/bin/bash
# Smoke tests for Iron Meridian (SDL3 C++ prototype)
# Tests: build, run, edge inputs, crash-free startup
#
# Usage: ./tools/smoke_tests.sh [project_root]
#
# Exit codes:
#   0 - all tests passed
#   1 - one or more tests failed

set -euo pipefail

PROJECT_ROOT="${1:-$(cd "$(dirname "$0")/.." && pwd)}"
cd "$PROJECT_ROOT"

PASS=0
FAIL=0
TOTAL=0

log_pass() { echo "  PASS: $1"; PASS=$((PASS + 1)); }
log_fail() { echo "  FAIL: $1"; FAIL=$((FAIL + 1)); }
log_info() { echo "  INFO: $1"; }

run_test() {
    local name="$1"
    shift
    TOTAL=$((TOTAL + 1))
    echo "Test: $name"
    if "$@"; then
        log_pass "$name"
    else
        log_fail "$name"
    fi
}

# ---------------------------------------------------------------------------
# Test 1: Clean build
# ---------------------------------------------------------------------------
test_build() {
    make clean > /dev/null 2>&1
    make > /tmp/smoke_build.log 2>&1
    local rc=$?
    if [ $rc -ne 0 ]; then
        echo "Build failed. See /tmp/smoke_build.log:"
        tail -20 /tmp/smoke_build.log
        return 1
    fi
    # Verify zero warnings
    if grep -qi "warning" /tmp/smoke_build.log; then
        echo "Build produced warnings:"
        grep -i "warning" /tmp/smoke_build.log
        return 1
    fi
    [ -x ./sdl3_game_template ]
}

# ---------------------------------------------------------------------------
# Test 2: Game starts and runs without crashing (headless, 5 seconds)
# ---------------------------------------------------------------------------
test_run() {
    # Use a virtual display if available (xvfb-run) for headless environments
    if command -v xvfb-run > /dev/null 2>&1; then
        xvfb-run -a --server-args="-screen 0 640x360x24" timeout 5 ./sdl3_game_template > /tmp/smoke_run.log 2>&1 || true
    else
        timeout 5 ./sdl3_game_template > /tmp/smoke_run.log 2>&1 || true
    fi
    # Game should exit cleanly (timeout kills it, rc=124 is expected)
    # We just need it to not segfault or abort immediately
    if grep -qi "segmentation fault\|abort\|core dumped\|SDL_Init failed\|SDL_CreateWindow failed" /tmp/smoke_run.log; then
        echo "Crash detected. See /tmp/smoke_run.log:"
        cat /tmp/smoke_run.log
        return 1
    fi
    return 0
}

# ---------------------------------------------------------------------------
# Test 3: Level files load correctly (240-char rows, valid format)
# ---------------------------------------------------------------------------
test_levels() {
    python3 - <<'PY'
import sys
errors = []
for name in ["level1.txt", "level2.txt"]:
    path = f"assets/{name}"
    with open(path) as f:
        content = f.read()
    # Check width/height/tilesize
    width = height = tilesize = None
    in_tiles = False
    tile_rows = []
    for line in content.splitlines():
        line = line.rstrip("\n")
        if line == "tiles:":
            in_tiles = True
            continue
        if line == "spawns:":
            in_tiles = False
            continue
        if in_tiles:
            tile_rows.append(line)
        elif line.startswith("width="):
            width = int(line.split("=", 1)[1])
        elif line.startswith("height="):
            height = int(line.split("=", 1)[1])
        elif line.startswith("tilesize="):
            tilesize = int(line.split("=", 1)[1])
    # Check all tile rows have exact width
    for i, row in enumerate(tile_rows):
        if len(row) != width:
            errors.append(f"{name}: tile row {i} has length {len(row)}, expected {width}")
    if len(tile_rows) != height:
        errors.append(f"{name}: {len(tile_rows)} tile rows, expected {height}")
    print(f"{name}: width={width} height={height} tilesize={tilesize} rows={len(tile_rows)}")
if errors:
    for e in errors:
        print(f"  ERROR: {e}")
    sys.exit(1)
print("All level files valid.")
PY
}

# ---------------------------------------------------------------------------
# Test 4: Sound files exist and are valid WAV
# ---------------------------------------------------------------------------
test_sounds() {
    python3 - <<'PY'
import os, wave, sys
sounds_dir = "assets/sounds"
expected = [
    "shoot_1.wav", "shoot_2.wav",
    "explosion_1.wav", "explosion_2.wav",
    "pickup_1.wav", "pickup_2.wav",
    "hit_1.wav", "hit_2.wav",
    "debris_hit_1.wav", "debris_hit_2.wav",
]
errors = []
for name in expected:
    path = os.path.join(sounds_dir, name)
    if not os.path.exists(path):
        errors.append(f"Missing: {path}")
        continue
    try:
        with wave.open(path, "rb") as w:
            if w.getnchannels() != 1:
                errors.append(f"{name}: not mono")
            if w.getsampwidth() != 2:
                errors.append(f"{name}: not 16-bit")
            if w.getframerate() != 22050:
                errors.append(f"{name}: not 22050 Hz")
    except wave.Error as e:
        errors.append(f"{name}: invalid WAV: {e}")
if errors:
    for e in errors:
        print(f"  ERROR: {e}")
    sys.exit(1)
print(f"All {len(expected)} sound files valid.")
PY
}

# ---------------------------------------------------------------------------
# Test 5: Level generation scripts produce valid output
# ---------------------------------------------------------------------------
test_level_scripts() {
    # Generate tile rows from the committed level files (between 'tiles:' and 'spawns:')
    awk '/^tiles:/{found=1; next} /^spawns:/{found=0} found' assets/level1.txt > /tmp/smoke_l1_committed.txt
    awk '/^tiles:/{found=1; next} /^spawns:/{found=0} found' assets/level2.txt > /tmp/smoke_l2_committed.txt

    # Generate tile rows from the build() functions (without running main() which writes files)
    python3 -c "
import sys; sys.path.insert(0, 'tools/levels')
import generate_level1, generate_level2
for row in generate_level1.build():
    print(''.join(row))
" > /tmp/smoke_l1_gen.txt 2>&1
    python3 -c "
import sys; sys.path.insert(0, 'tools/levels')
import generate_level1, generate_level2
for row in generate_level2.build():
    print(''.join(row))
" > /tmp/smoke_l2_gen.txt 2>&1

    if ! diff -q /tmp/smoke_l1_committed.txt /tmp/smoke_l1_gen.txt > /dev/null 2>&1; then
        echo "Level 1 generation is non-deterministic or mismatched."
        return 1
    fi
    if ! diff -q /tmp/smoke_l2_committed.txt /tmp/smoke_l2_gen.txt > /dev/null 2>&1; then
        echo "Level 2 generation is non-deterministic or mismatched."
        return 1
    fi
    echo "Level generation scripts deterministic and match committed files."
}

# ---------------------------------------------------------------------------
# Test 6: Sound generation script runs without error
# ---------------------------------------------------------------------------
test_sound_script() {
    python3 tools/generate_sounds.py > /tmp/smoke_snd.log 2>&1
    local rc=$?
    if [ $rc -ne 0 ]; then
        echo "Sound generation failed:"
        cat /tmp/smoke_snd.log
        return 1
    fi
    echo "Sound generation script runs cleanly."
}

# ---------------------------------------------------------------------------
# Run all tests
# ---------------------------------------------------------------------------
echo "=== Iron Meridian Smoke Tests ==="
echo "Project root: $PROJECT_ROOT"
echo

run_test "Clean build (zero warnings)" test_build
run_test "Game starts and runs (5s)" test_run
run_test "Level files valid format" test_levels
run_test "Sound files valid WAV" test_sounds
run_test "Level generation scripts deterministic" test_level_scripts
run_test "Sound generation script runs" test_sound_script

echo
echo "=== Results: $PASS/$TOTAL passed, $FAIL failed ==="
if [ $FAIL -gt 0 ]; then
    exit 1
fi
exit 0
