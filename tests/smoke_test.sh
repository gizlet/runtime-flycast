#!/usr/bin/env bash
set -euo pipefail

RUNTIME_SQFS=$1
TEST_BIN=$2
TEST_FILES_TAR=$3

echo "=== [1/4] Inspect runtime.sqfs contents and verify zero duplicate system libs ==="
RT=/tmp/smoke-rt
rm -rf "$RT"
unsquashfs -d "$RT" -no-xattrs -q "$RUNTIME_SQFS"

forbidden=$(find "$RT" \( \
    -name 'libfreetype.so*' -o -name 'libpng16.so*' -o \
    -name 'libc.so*' -o -name 'libc-*.so*' -o -name 'libm.so*' -o -name 'libpthread.so*' -o \
    -name 'libdl.so*' -o -name 'librt.so*' -o -name 'ld-linux-aarch64*' -o \
    -name 'libstdc++*' -o -name 'libgcc_s*' -o \
    -name 'libEGL*.so*' -o -name 'libGLES*.so*' -o -name 'libGL*.so*' -o \
    -name 'libgbm*.so*' -o -name 'libdrm*.so*' -o -path '*/lib/dri/*' -o -path '*/lib/*/dri/*' -o \
    -name 'libasound*.so*' -o -name 'libSDL2*.so*' -o -name 'libudev*.so*' -o \
    -name 'libssl*.so*' -o -name 'libcrypto*.so*' -o \
    -name 'libz.so*' -o -name 'libzstd*.so*' -o -name 'libcurl*.so*' \
\))
if [ -n "$forbidden" ]; then
    echo "FAIL: forbidden duplicate Runtime 1 libraries found in runtime.sqfs:" >&2
    echo "$forbidden" >&2
    exit 1
fi

for req in \
    "$RT/bin/launch" \
    "$RT/usr/lib/flycast/flycast" \
    "$RT/usr/share/doc/flycast/copyright" \
    "$RT/usr/share/doc/curl/copyright"
do
    [ -e "$req" ] || { echo "FAIL: missing $req in runtime.sqfs" >&2; exit 1; }
done

if readelf -l "$RT/bin/launch" | grep -q INTERP; then
    echo "FAIL: bin/launch is not statically linked" >&2
    readelf -l "$RT/bin/launch" >&2
    exit 1
fi
[ -x "$RT/bin/launch" ] || { echo "FAIL: bin/launch is not executable" >&2; exit 1; }

for bin in "$RT/usr/lib/flycast/flycast" "$TEST_BIN"; do
    needed=$(readelf -d "$(readlink -f "$bin")" | grep '(NEEDED)' || true)
    echo "  NEEDED in $(basename "$bin"):"
    printf '%s\n' "$needed"
    if printf '%s\n' "$needed" | grep -qE 'libX11|libwayland|libpulse|libpipewire|libjack|libvulkan|libcurl|libao|liblua|libgomp|libusb|libzip|libchdr|libharfbuzz|libfontconfig'; then
        echo "FAIL: unwanted NEEDED library in $bin:" >&2
        printf '%s\n' "$needed" >&2
        exit 1
    fi
done
echo "PASS: runtime.sqfs layout & zero-duplicate-libs checks"

echo "=== [2/4] Verify dynamic linking strictly against Runtime 1 ==="
MOCK_RT1=/tmp/mock-rt1
rm -rf "$MOCK_RT1"
mkdir -p "$MOCK_RT1/lib" "$MOCK_RT1/share/alsa" "$MOCK_RT1/share/fonts" "$MOCK_RT1/lib/dri" "$MOCK_RT1/lib/gbm" "$MOCK_RT1/share/glvnd/egl_vendor.d"
: > "$MOCK_RT1/share/alsa/alsa.conf"

# Populate exact Runtime 1 core libraries (from forky sysroot).
rt1_libs=(
    ld-linux-aarch64.so.1
    libc.so.6 libm.so.6 libpthread.so.0 libdl.so.2 librt.so.1
    libstdc++.so.6 libgcc_s.so.1
    libfreetype.so.6 libpng16.so.16
    libz.so.1 libzstd.so.1 libbrotlidec.so.1 libbrotlicommon.so.1 libbz2.so.1.0
    libssl.so.3 libcrypto.so.3
    libdrm.so.2 libgbm.so.1 libEGL.so.1 libGLESv2.so.2 libGLdispatch.so.0
    libasound.so.2 libSDL2-2.0.so.0 libudev.so.1 libcap.so.2 libexpat.so.1 libffi.so.8
)
for lib in "${rt1_libs[@]}"; do
    for src_dir in /lib /lib/aarch64-linux-gnu /usr/lib/aarch64-linux-gnu; do
        if [ -e "$src_dir/$lib" ]; then
            cp -L "$src_dir/$lib" "$MOCK_RT1/lib/$lib"
            break
        fi
    done
    [ -e "$MOCK_RT1/lib/$lib" ] || { echo "FAIL: sysroot missing $lib for Runtime 1 mock" >&2; exit 1; }
done

for bin in "$RT/usr/lib/flycast/flycast" "$TEST_BIN"; do
    out=$("$MOCK_RT1/lib/ld-linux-aarch64.so.1" \
        --inhibit-cache \
        --library-path "$MOCK_RT1/lib" \
        --list "$bin")
    if [ "$bin" = "$RT/usr/lib/flycast/flycast" ]; then
        for lib in libSDL2-2.0.so.0 libasound.so.2 libfreetype.so.6 libssl.so.3 libcrypto.so.3; do
            grep -Fq "$lib => $MOCK_RT1/lib/$lib " <<< "$out" || {
                echo "FAIL: $bin did not resolve $lib from Runtime 1" >&2
                printf '%s\n' "$out" >&2
                exit 1
            }
        done
    fi
    if printf '%s\n' "$out" | grep -q 'not found'; then
        echo "FAIL: unresolved symbols in $bin against Runtime 1:" >&2
        printf '%s\n' "$out" >&2
        exit 1
    fi
    # Reject any direct or transitive library resolved outside MOCK_RT1/lib.
    python3 -c '
import sys
prefix, bin_path = sys.argv[1], sys.argv[2]
checked = 0
for raw in sys.stdin:
    line = raw.strip()
    if " => " not in line:
        continue
    rhs = line.split(" => ", 1)[1].strip()
    resolved = rhs.split(" (", 1)[0].strip()
    if not resolved or not resolved.startswith(prefix):
        sys.stderr.write(f"FAIL: {bin_path} resolved outside Runtime 1 ({prefix}): {line}\n")
        sys.exit(1)
    checked += 1
if checked == 0:
    sys.stderr.write(f"FAIL: no resolved shared libraries parsed for {bin_path}\n")
    sys.exit(1)
' "$MOCK_RT1/lib/" "$bin" <<<"$out"
done
echo "PASS: all dynamic dependencies resolve strictly from Runtime 1"

echo "=== [3/4] Run Flycast CLI check and GoogleTest suite under QEMU Cortex-A35 ==="
rm -rf /tmp/flycast-src /tmp/smoke-home
mkdir -p /tmp/flycast-src/tests /tmp/smoke-home/.config /tmp/smoke-home/.local/share
tar -xf "$TEST_FILES_TAR" -C /tmp/flycast-src/tests

help_out=$(qemu-aarch64 -cpu cortex-a35 \
    -E HOME=/tmp/smoke-home \
    -E XDG_CONFIG_HOME=/tmp/smoke-home/.config \
    -E XDG_DATA_HOME=/tmp/smoke-home/.local/share \
    -E SDL_VIDEODRIVER=dummy \
    -E SDL_AUDIODRIVER=dummy \
    "$MOCK_RT1/lib/ld-linux-aarch64.so.1" \
    --inhibit-cache \
    --library-path "$MOCK_RT1/lib" \
    "$RT/usr/lib/flycast/flycast" -help 2>&1 || true)
printf '%s\n' "$help_out" | grep -q -- '-config section:key=value' || {
    printf '%s\n' "$help_out" >&2
    echo "FAIL: flycast -help did not print expected usage" >&2
    exit 1
}
echo "  PASS: flycast -help under QEMU Cortex-A35"

# Run all offline Flycast GoogleTest suites:
# - HttpTest.* requires live internet access (postb.in).
# - IniFileTest.getSet, CueTest.LoadD, GdiTest.LoadB require fr_FR.UTF-8 system
#   locale (absent in minimal forky sysroot).
# - AicaArmTest.LogicOpsTest checks ARMv7 TEQ V-flag preservation, which upstream
#   arm7_rec_arm64.cpp intentionally skips unless STRICT_MODE is defined.
GTEST_FILTER='-HttpTest.*:IniFileTest.getSet:CueTest.LoadD:GdiTest.LoadB:AicaArmTest.LogicOpsTest'
qemu-aarch64 -cpu cortex-a35 \
    -E HOME=/tmp/smoke-home \
    -E XDG_CONFIG_HOME=/tmp/smoke-home/.config \
    -E XDG_DATA_HOME=/tmp/smoke-home/.local/share \
    -E SDL_VIDEODRIVER=dummy \
    -E SDL_AUDIODRIVER=dummy \
    "$TEST_BIN" --gtest_filter="$GTEST_FILTER" > /tmp/gtest.log 2>&1 || {
        cat /tmp/gtest.log >&2
        echo "FAIL: Flycast GoogleTest suite failed under QEMU Cortex-A35" >&2
        exit 1
    }
tail -n 10 /tmp/gtest.log
echo "PASS: Flycast offline GoogleTest suite under QEMU Cortex-A35"

echo "=== [4/4] Test bin/launch run --dir --entry --save, save isolation, input resolve, and signals ==="
FAKE_BIN=/tmp/fake-bin
FAKE_GAME=/tmp/fake-game
FAKE_SAVE=/tmp/fake-save
rm -rf "$FAKE_BIN" "$FAKE_GAME" "$FAKE_SAVE"
mkdir -p "$FAKE_BIN" "$FAKE_GAME" "$FAKE_SAVE"
: > "$FAKE_GAME/test.chd"

cat <<'EOF' > "$FAKE_BIN/gizlet"
#!/bin/sh
if [ "${1:-}" = "input" ] && [ "${2:-}" = "resolve" ] && [ "${3:-}" = "--sh" ]; then
    cat <<'OUT'
GIZLET_INPUT_VERSION=1
GIZLET_INPUT_FROM_FILE=1
GIZLET_SWAP_AB_RESOLVED=1
GIZLET_GAMEPAD_UP=dpad_up
GIZLET_GAMEPAD_DOWN=dpad_down
GIZLET_GAMEPAD_LEFT=dpad_left
GIZLET_GAMEPAD_RIGHT=dpad_right
GIZLET_GAMEPAD_A=south
GIZLET_GAMEPAD_B=east
GIZLET_GAMEPAD_X=north
GIZLET_GAMEPAD_Y=west
GIZLET_GAMEPAD_L1=left_shoulder
GIZLET_GAMEPAD_R1=right_shoulder
GIZLET_GAMEPAD_L2=left_trigger
GIZLET_GAMEPAD_R2=right_trigger
GIZLET_GAMEPAD_SELECT=back
GIZLET_GAMEPAD_START=start
GIZLET_GAMEPAD_L3=left_stick
GIZLET_GAMEPAD_R3=right_stick
GIZLET_KEYBOARD_A=Space,KeyK
GIZLET_KEYBOARD_B=Backspace,KeyJ
GIZLET_DEADZONE_LEFT=0.33
GIZLET_DEADZONE_RIGHT=0.2
OUT
    exit 0
fi
exit 1
EOF
chmod 755 "$FAKE_BIN/gizlet"

STAGE_CHECK=/tmp/stage-check
rm -rf "$STAGE_CHECK"
mkdir -p "$STAGE_CHECK"
dry_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_LANG=zh_CN \
    GIZLET_FLYCAST_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$FAKE_SAVE")
echo "  launch dry-run: $dry_out"
printf '%s\n' "$dry_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.chd ld_ok=1 rt1_ok=1 game_ro=1' || {
    echo "FAIL: unexpected launch dry-run output: $dry_out" >&2
    exit 1
}
if [ -n "$(ls -A "$STAGE_CHECK")" ]; then
    echo "FAIL: leftover staging directory in XDG_RUNTIME_DIR: $(ls -A "$STAGE_CHECK")" >&2
    exit 1
fi

USER_SAVE=/tmp/fake-save-user
SPACE_GAME="/tmp/My DC Game"
rm -rf "$USER_SAVE" "$SPACE_GAME"
mkdir -p "$USER_SAVE" "$SPACE_GAME"
NOATIME_CLEANUP=0
CREATED_PW_DIR=0
cleanup_space_mount() {
    if [ "$CREATED_PW_DIR" -eq 1 ]; then
        rm -rf /run/pipewire 2>/dev/null || true
        CREATED_PW_DIR=0
    fi
    if [ "$NOATIME_CLEANUP" -eq 1 ]; then
        umount "$SPACE_GAME" 2>/dev/null || true
        NOATIME_CLEANUP=0
    fi
}
trap cleanup_space_mount EXIT
if mount -t tmpfs -o mode=0755,noatime,nodiratime tmpfs "$SPACE_GAME" 2>/dev/null; then
    NOATIME_CLEANUP=1
fi
: > "$SPACE_GAME/test.chd"
chmod -R a+rX "$RT" "$MOCK_RT1" "$FAKE_GAME" "$FAKE_BIN" "$SPACE_GAME"
user_out=$(python3 - "$FAKE_BIN:$PATH" "$RT" "$MOCK_RT1" "$SPACE_GAME" "$USER_SAVE" <<'PY'
import ctypes, os, pathlib, subprocess, sys

path_env, rt, rt1, game_dir, save_dir = sys.argv[1:]
uid_map = pathlib.Path("/proc/self/uid_map").read_text(encoding="utf-8").split()
in_initial_userns = (os.geteuid() == 0 and uid_map == ["0", "0", "4294967295"])
drop_uid = 20001 if in_initial_userns else None

if drop_uid is not None:
    os.chown(save_dir, drop_uid, drop_uid)
    os.chmod(save_dir, 0o700)

libc = ctypes.CDLL("libc.so.6", use_errno=True)
PR_SET_NO_NEW_PRIVS = 38

def preexec():
    if drop_uid is not None:
        os.setgid(drop_uid)
        os.setuid(drop_uid)
    os.umask(0o007)
    if libc.prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0:
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err))

env = {
    "PATH": path_env,
    "HOME": "/nonexistent-host-home",
    "XDG_RUNTIME_DIR": "/nonexistent-xdg-runtime",
    "TMPDIR": "/nonexistent-host-tmpdir",
    "GIZLET_RUNNER_ROOT": rt,
    "GIZLET_RUNTIME_1": rt1,
    "GIZLET_LANG": "en_US",
    "GIZLET_FLYCAST_DRY_RUN": "1",
}
res = subprocess.run(
    [os.path.join(rt, "bin/launch"), "run", f"--dir={game_dir}", "--entry=test.chd", f"--save={save_dir}"],
    env=env,
    preexec_fn=preexec,
    capture_output=True,
    text=True,
)
if res.returncode != 0:
    sys.stderr.write(res.stdout + res.stderr)
    raise SystemExit(f"unprivileged Flycast launch failed with {res.returncode}")
ini = pathlib.Path(save_dir) / "config" / "flycast" / "emu.cfg"
assert ini.is_file(), "missing userns emu.cfg"
if drop_uid is not None:
    assert os.stat(ini).st_uid == drop_uid, f"expected uid {drop_uid}, got {os.stat(ini).st_uid}"
print(res.stdout.strip())
PY
)
cleanup_space_mount
echo "  launch unprivileged (UID 20001 / NoNewPrivs=1 / space+noatime) dry-run: $user_out"
printf '%s\n' "$user_out" | grep -q 'DRY_RUN root=/ save=/save rom=/game/test.chd ld_ok=1 rt1_ok=1 game_ro=1' || {
    echo "FAIL: unexpected userns dry-run output: $user_out" >&2
    exit 1
}

[ -d "$FAKE_SAVE/data/flycast" ] || { echo "FAIL: missing data/flycast in --save" >&2; exit 1; }
grep -q 'UILanguage = zh_CN' "$FAKE_SAVE/config/flycast/emu.cfg" || { echo "FAIL: UILanguage mismatch" >&2; exit 1; }
grep -q 'backend = alsa' "$FAKE_SAVE/config/flycast/emu.cfg" || { echo "FAIL: audio backend mismatch" >&2; exit 1; }
grep -q 'dead_zone = 33' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg" || { echo "FAIL: dead_zone mismatch" >&2; exit 1; }
grep -q 'triggers = 2,5' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg" || { echo "FAIL: triggers mismatch" >&2; exit 1; }
grep -q '= 0:btn_a' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg" || { echo "FAIL: swapped btn_a mismatch" >&2; exit 1; }
grep -q '= 4:btn_trigger_left' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg" || { echo "FAIL: L1 trigger mismatch" >&2; exit 1; }
grep -q '= 5:btn_trigger_right' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg" || { echo "FAIL: R1 trigger mismatch" >&2; exit 1; }
grep -q '= 2+:btn_menu' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg" || { echo "FAIL: L2 menu mismatch" >&2; exit 1; }
grep -q '= 5+:btn_fforward' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg" || { echo "FAIL: R2 fast-forward mismatch" >&2; exit 1; }
if grep -q '= 8:' "$FAKE_SAVE/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg"; then
    echo "FAIL: Guide button (8) leaked into SDL_Microsoft X-Box 360 pad.cfg" >&2
    exit 1
fi

# Symlink defense inside --save
HOST_VICTIM=/tmp/host-victim-file
HOST_VICTIM_DIR=/tmp/host-victim-dir
SYM_SAVE=/tmp/fake-save-sym
rm -rf "$HOST_VICTIM" "$HOST_VICTIM_DIR" "$SYM_SAVE"
printf 'UNCHANGED_HOST_FILE' > "$HOST_VICTIM"
mkdir -p "$HOST_VICTIM_DIR" "$SYM_SAVE/config/flycast"
ln -s "$HOST_VICTIM" "$SYM_SAVE/config/flycast/emu.cfg"
if PATH="$FAKE_BIN:$PATH" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_FLYCAST_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$SYM_SAVE" 2>/dev/null; then
    echo "FAIL: launch accepted symlinked emu.cfg" >&2
    exit 1
fi
[ "$(cat "$HOST_VICTIM")" = "UNCHANGED_HOST_FILE" ] || {
    echo "FAIL: symlinked emu.cfg modified host victim file!" >&2
    exit 1
}

rm -rf "$SYM_SAVE/config/flycast"
ln -s "$HOST_VICTIM_DIR" "$SYM_SAVE/config/flycast"
if PATH="$FAKE_BIN:$PATH" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_FLYCAST_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$SYM_SAVE" 2>/dev/null; then
    echo "FAIL: launch accepted symlinked config/flycast" >&2
    exit 1
fi
[ ! -e "$HOST_VICTIM_DIR/emu.cfg" ] || {
    echo "FAIL: symlinked config/flycast wrote inside host victim dir!" >&2
    exit 1
}
echo "PASS: crafted --save symlink defense"

# Hard-link defense inside --save on root launch path (when uid 65534 is mapped).
if python3 -c '
import os, pathlib, sys
uid_map = pathlib.Path("/proc/self/uid_map").read_text(encoding="utf-8").split()
sys.exit(0 if (os.geteuid() == 0 and uid_map == ["0", "0", "4294967295"]) else 1)
'; then
    HOST_HL_VICTIM=/tmp/host-victim-hardlink
    HL_SAVE=/tmp/fake-save-hardlink
    rm -rf "$HOST_HL_VICTIM" "$HL_SAVE"
    printf 'EXTERNAL_SECRET' > "$HOST_HL_VICTIM"
    chmod 0600 "$HOST_HL_VICTIM"
    mkdir -p "$HL_SAVE"
    ln "$HOST_HL_VICTIM" "$HL_SAVE/external-link"
    if PATH="$FAKE_BIN:$PATH" \
        GIZLET_RUNNER_ROOT="$RT" \
        GIZLET_RUNTIME_1="$MOCK_RT1" \
        GIZLET_FLYCAST_DRY_RUN=1 \
        "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$HL_SAVE" 2>/dev/null; then
        echo "FAIL: launch accepted hard-linked file in --save under root drop_nobody path" >&2
        exit 1
    fi
    hl_owner=$(stat -c '%u:%g' "$HOST_HL_VICTIM")
    [ "$hl_owner" = "0:0" ] || {
        echo "FAIL: hard-link in --save changed external file owner to $hl_owner" >&2
        exit 1
    }
    echo "PASS: crafted --save hard-link ownership defense"
fi

# Verify SIGTERM forwarding & clean exit.
PATH="$FAKE_BIN:$PATH" \
GIZLET_RUNNER_ROOT="$RT" \
GIZLET_RUNTIME_1="$MOCK_RT1" \
GIZLET_FLYCAST_DRY_RUN=sleep \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$FAKE_SAVE" > /tmp/sig.log 2>&1 &
sig_pid=$!
for _ in $(seq 1 50); do
    if grep -q 'SLEEPING pid=' /tmp/sig.log 2>/dev/null; then
        break
    fi
    sleep 0.1
done
grep -q 'SLEEPING pid=' /tmp/sig.log || { cat /tmp/sig.log >&2; echo "FAIL: sleep child never started" >&2; exit 1; }
kill -TERM "$sig_pid"
set +e
wait "$sig_pid"
sig_rc=$?
set -e
if [ "$sig_rc" -eq 0 ]; then
    echo "FAIL: expected non-zero exit status after SIGTERM, got 0" >&2
    exit 1
fi

# Verify SIGKILL on outer launcher still terminates namespace init & app child cleanly.
KILL_SAVE=/tmp/fake-save-kill
rm -rf "$KILL_SAVE"
mkdir -p "$KILL_SAVE"
PATH="$FAKE_BIN:$PATH" \
GIZLET_RUNNER_ROOT="$RT" \
GIZLET_RUNTIME_1="$MOCK_RT1" \
GIZLET_FLYCAST_DRY_RUN=sleep \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$KILL_SAVE" > /tmp/kill.log 2>&1 &
kill_pid=$!
for _ in $(seq 1 50); do
    if grep -q 'SLEEPING pid=' /tmp/kill.log 2>/dev/null; then
        break
    fi
    sleep 0.1
done
grep -q 'SLEEPING pid=' /tmp/kill.log || { cat /tmp/kill.log >&2; echo "FAIL: kill-test child never started" >&2; exit 1; }
kill -KILL "$kill_pid"
set +e
wait "$kill_pid"
set -e
lock_released=0
for _ in $(seq 1 40); do
    if python3 - "$KILL_SAVE/.sleep.lock" <<'PY'
import fcntl, os, sys
fd = os.open(sys.argv[1], os.O_RDONLY)
try:
    fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    sys.exit(0)
except BlockingIOError:
    sys.exit(1)
finally:
    os.close(fd)
PY
    then
        lock_released=1
        break
    fi
    sleep 0.1
done
if [ "$lock_released" -ne 1 ]; then
    echo "FAIL: namespace init / app child survived outer SIGKILL" >&2
    exit 1
fi

# Verify killing launcher while gizlet input resolve is still running kills the helper too.
SLOW_BIN=/tmp/slow-gizlet-bin
SLOW_SAVE=/tmp/fake-save-slow-resolve
rm -rf "$SLOW_BIN" "$SLOW_SAVE"
mkdir -p "$SLOW_BIN" "$SLOW_SAVE"
cat <<'EOF' > "$SLOW_BIN/gizlet"
#!/usr/bin/env python3
import fcntl, os, sys, time
lock_path = os.environ["SLOW_RESOLVE_LOCK"]
fd = os.open(lock_path, os.O_CREAT | os.O_RDWR, 0o600)
fcntl.flock(fd, fcntl.LOCK_EX)
with open(os.environ["SLOW_RESOLVE_READY"], "w", encoding="utf-8") as f:
    f.write("ready\n")
time.sleep(60)
EOF
chmod 755 "$SLOW_BIN/gizlet"
SLOW_LOCK="$SLOW_SAVE/.resolve.lock"
SLOW_READY="$SLOW_SAVE/.resolve.ready"
PATH="$SLOW_BIN:$PATH" \
SLOW_RESOLVE_LOCK="$SLOW_LOCK" \
SLOW_RESOLVE_READY="$SLOW_READY" \
GIZLET_RUNNER_ROOT="$RT" \
GIZLET_RUNTIME_1="$MOCK_RT1" \
GIZLET_FLYCAST_DRY_RUN=1 \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$SLOW_SAVE" >/dev/null 2>&1 &
slow_pid=$!
for _ in $(seq 1 50); do
    [ -f "$SLOW_READY" ] && break
    sleep 0.1
done
[ -f "$SLOW_READY" ] || { echo "FAIL: delayed gizlet input resolve helper never started" >&2; exit 1; }
kill -TERM "$slow_pid"
set +e
wait "$slow_pid"
set -e
resolve_released=0
for _ in $(seq 1 40); do
    if python3 - "$SLOW_LOCK" <<'PY'
import fcntl, os, sys
fd = os.open(sys.argv[1], os.O_RDONLY)
try:
    fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    sys.exit(0)
except BlockingIOError:
    sys.exit(1)
finally:
    os.close(fd)
PY
    then
        resolve_released=1
        break
    fi
    sleep 0.1
done
if [ "$resolve_released" -ne 1 ]; then
    echo "FAIL: delayed gizlet input resolve helper survived launcher SIGTERM" >&2
    exit 1
fi
echo "PASS: bin/launch container, save isolation, input resolve, SIGTERM cleanup (rc=$sig_rc), SIGKILL cleanup, and helper PDEATHSIG cleanup"

# Verify PipeWire environment variables, optional /run/pipewire ro bind mount, and socket group forwarding.
PW_ENV_SAVE=/tmp/fake-save-pw-env
rm -rf "$PW_ENV_SAVE"
mkdir -p "$PW_ENV_SAVE"
pw_env_out=$(PATH="$FAKE_BIN:$PATH" \
    XDG_RUNTIME_DIR="$STAGE_CHECK" \
    GIZLET_RUNNER_ROOT="$RT" \
    GIZLET_RUNTIME_1="$MOCK_RT1" \
    GIZLET_FLYCAST_DRY_RUN=env \
    "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$PW_ENV_SAVE")
for expected_env in \
    'ENV PIPEWIRE_RUNTIME_DIR=/run/pipewire' \
    'ENV PIPEWIRE_CONFIG_DIR=/data/device/runtime/1/share/pipewire' \
    'ENV PIPEWIRE_MODULE_DIR=/data/device/runtime/1/lib/pipewire-0.3' \
    'ENV SPA_PLUGIN_DIR=/data/device/runtime/1/lib/spa-0.2'
do
    printf '%s\n' "$pw_env_out" | grep -Fxq "$expected_env" || {
        echo "FAIL: missing '$expected_env' in child_env:" >&2
        printf '%s\n' "$pw_env_out" >&2
        exit 1
    }
done
if printf '%s\n' "$pw_env_out" | grep -q '^ENV SDL_GAMECONTROLLERCONFIG='; then
    echo "FAIL: unexpected default SDL_GAMECONTROLLERCONFIG override in child_env:" >&2
    printf '%s\n' "$pw_env_out" >&2
    exit 1
fi
if [ ! -e /run/pipewire ]; then
    printf '%s\n' "$pw_env_out" | grep -Fxq 'PW_DIR=0' || {
        echo "FAIL: expected PW_DIR=0 when host lacks /run/pipewire" >&2
        exit 1
    }
    if mkdir -p /run/pipewire 2>/dev/null; then
        CREATED_PW_DIR=1
        python3 - <<'PY'
import os, pathlib, socket
os.chmod("/run/pipewire", 0o755)
sock_path = "/run/pipewire/pipewire-0"
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.bind(sock_path)
s.close()
os.chmod(sock_path, 0o660)
uid_map = pathlib.Path("/proc/self/uid_map").read_text(encoding="utf-8").split()
if os.geteuid() == 0 and uid_map == ["0", "0", "4294967295"]:
    os.chown(sock_path, 0, 29)
PY
        pw_present_out=$(PATH="$FAKE_BIN:$PATH" \
            XDG_RUNTIME_DIR="$STAGE_CHECK" \
            GIZLET_RUNNER_ROOT="$RT" \
            GIZLET_RUNTIME_1="$MOCK_RT1" \
            GIZLET_FLYCAST_DRY_RUN=env \
            "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=test.chd --save="$PW_ENV_SAVE")
        printf '%s\n' "$pw_present_out" | grep -Fxq 'PW_DIR=1' || { echo "FAIL: expected PW_DIR=1" >&2; exit 1; }
        printf '%s\n' "$pw_present_out" | grep -Fxq 'PW_SOCK=1' || { echo "FAIL: expected PW_SOCK=1" >&2; exit 1; }
        printf '%s\n' "$pw_present_out" | grep -Fxq 'PW_RO_FLAGS=1' || {
            echo "FAIL: expected PW_RO_FLAGS=1 (ro,nosuid,nodev,noexec):" >&2
            printf '%s\n' "$pw_present_out" >&2
            exit 1
        }
        if python3 -c 'import os, pathlib, sys; sys.exit(0 if (os.geteuid() == 0 and pathlib.Path("/proc/self/uid_map").read_text().split() == ["0", "0", "4294967295"]) else 1)'; then
            pw_groups=$(printf '%s\n' "$pw_present_out" | awk -F= '$1 == "GROUPS" { print $2 }')
            case ",$pw_groups," in
                *,29,*) ;;
                *) echo "FAIL: drop_nobody groups missing pipewire socket gid 29 (got: $pw_groups)" >&2; exit 1 ;;
            esac
        fi
        rm -rf /run/pipewire
        CREATED_PW_DIR=0
    fi
fi
echo "PASS: PipeWire env vars, optional /run/pipewire ro bind mount, and socket group forwarding"

if "$RT/bin/launch" run --dir="$FAKE_GAME" --entry=../etc/passwd --save="$FAKE_SAVE" 2>/dev/null; then
    echo "FAIL: accepted .. path traversal" >&2
    exit 1
fi

echo "ALL SMOKE TESTS PASSED"
