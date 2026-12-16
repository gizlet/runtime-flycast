# Gizlet Shared Runtime Contract (`io.gizlet.runtime-flycast`)

This repository is part of the Gizlet Schema 3 `kind = "runtime"` architecture.

## Invariants
1. **Debian snapshot alignment**: Always build against Debian `forky` arm64 snapshot `20261208T000000Z` (matching `gizlet/os/runtime/packages.json`).
2. **No duplicate system libraries**: NEVER bundle `libc6`, `ld-linux-aarch64.so.1`, `libstdc++6`, `libgcc_s`, Mesa (`libEGL*`, `libGLES*`, `libGL*`, `libgbm*`, `libdrm*`, `dri/*`), ALSA (`libasound*`), `libSDL2*`, `libfreetype*`, `libpng16*`, `libssl*`, `libcrypto*`, `libz*`, `libzstd*`, or `libudev*` inside `runtime.sqfs`. All `runtime-*` packages share Gizlet OS `Runtime 1` (`GIZLET_RUNTIME_1`, default `/data/device/runtime/1`) and bind `Runtime 1/lib/ld-linux-aarch64.so.1` to `/lib/ld-linux-aarch64.so.1` inside their container/namespace.
3. **Schema 3 `kind = "runtime"`**: `gizlet.toml` sets `kind = "runtime"`, `runtime = 1`, `[[packages]]` sets `rootfs = "runtime.sqfs"` and `entry = "bin/launch"`, and `manifest.json` emits `"schema": 3`.
4. **Unified Runner CLI**:
   `bin/launch run --dir=<app_or_payload_dir> --entry=<manifest.entry> --save=<save_dir> [-- <manifest.args...>]`
   Reads `GIZLET_APP_ID`, `GIZLET_APP_DIR`, `GIZLET_SAVE_DIR`, `GIZLET_LANG`, `GIZLET_SWAP_AB`, `GIZLET_RUNTIME_1`, `GIZLET_RUNNER_ROOT`, `GIZLET_PAYLOAD_ROOT`, `GIZLET_RUNTIMES_JSON`.
5. **Non-root execution model**: Must work under unprivileged `UID >= 20000` with `PR_SET_NO_NEW_PRIVS=1`, read-only app/runtime mounts, and `0700` save directories. Never leave background processes behind on exit or outer `SIGKILL`.
6. **Handheld controls**: `Fn` (Guide) is strictly reserved for Gizlet OS. `L1`/`R1` map to Dreamcast L/R triggers, `L2` opens Flycast's pause/settings menu, and `R2` toggles fast-forward.
7. **Compliance**: Ship `NOTICE.md` and `-source.tar` in `dist/sources/` for all GPL/LGPL, vendored, and statically linked components included in the package.
8. **Bazel + `gizlet_os` build system**: Uses **Bazel** (`MODULE.bazel` depending on `gizlet_os`, `debian_rootfs`, and `krun_action`) so Apple Silicon macOS (`bazel build ...` via `libkrun`) and GitHub `ubuntu-24.04-arm` CI (via Linux namespaces) execute the exact same reproducible build. Do NOT use bare `mmdebstrap` outside Bazel.
