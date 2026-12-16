#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

BAZEL=${BAZEL:-bazel}
if ! command -v "$BAZEL" >/dev/null 2>&1 && [ -x /opt/homebrew/bin/bazel ]; then
    BAZEL=/opt/homebrew/bin/bazel
fi

cmd=${1:-all}
target=aarch64-unknown-linux-gnu
tier=lite

UPSTREAM_TARGETS=(
    @flycast_src//file
    @flycast_libchdr_src//file
    @flycast_asio_src//file
    @flycast_libjuice_src//file
    @flycast_websocketpp_src//file
    @flycast_tinygettext_src//file
    @flycast_tinycmmc_src//file
    @flycast_rcheevos_src//file
    @flycast_googletest_src//file
    @curl_src//file
)

build_bazel() {
    "$BAZEL" build //app:launch //app:launch_relink //runtime:runtime //runtime:flycast //runtime:curl \
        "${UPSTREAM_TARGETS[@]}" \
        @debian_forky_sources//:sources @debian_forky_flycast//:debs
}

test_bazel() {
    "$BAZEL" test --test_output=errors //...
    python3 tests/package_test.py
}

package_dist() {
    local meta version pkg_id out_dir launch_bin relink_tar rootfs_sqfs curl_tar flycast_cr libc6_deb
    meta=$(python3 - <<'PY'
from pathlib import Path
import sys
sys.path.insert(0, "scripts")
from manifest import load_toml
d = load_toml(Path("gizlet.toml"))
print(d["id"])
print(d["version"])
PY
)
    pkg_id=$(printf '%s\n' "$meta" | sed -n '1p')
    version=$(printf '%s\n' "$meta" | sed -n '2p')

    out_dir="$ROOT/dist"
    mkdir -p "$out_dir/sources"

    local execroot
    execroot=$("$BAZEL" info execution_root)

    launch_bin=$("$BAZEL" cquery --output=files //app:launch | head -n 1)
    relink_tar=$("$BAZEL" cquery --output=files //app:launch_relink | head -n 1)
    rootfs_sqfs=$("$BAZEL" cquery --output=files //runtime:runtime | head -n 1)
    curl_tar=$("$BAZEL" cquery --output=files //runtime:curl | head -n 1)
    flycast_cr=$("$BAZEL" cquery --output=files //runtime:flycast | grep 'flycast\.copyright$' | head -n 1)
    libc6_deb="$execroot/$("$BAZEL" cquery --output=files @debian_forky_flycast//:debs | grep '/libc6\.deb$' | head -n 1)"

    local -a upstream_args=()
    for tgt in "${UPSTREAM_TARGETS[@]}"; do
        local rel
        rel=$("$BAZEL" cquery --output=files "$tgt" | head -n 1)
        upstream_args+=(--upstream "$execroot/$rel")
    done

    local -a deb_src_args=()
    while IFS= read -r rel; do
        [ -n "$rel" ] || continue
        deb_src_args+=(--debian-source "$execroot/$rel")
    done < <("$BAZEL" cquery --output=files @debian_forky_sources//:sources)
    if [ "${#deb_src_args[@]}" -eq 0 ]; then
        echo "Error: @debian_forky_sources//:sources produced no Debian source files" >&2
        exit 1
    fi

    local manifest_tmp="$out_dir/manifest.json"
    local notice_path="$out_dir/sources/${pkg_id}-${version}-NOTICE.md"
    local gzl_path="$out_dir/${pkg_id}-${version}-${target}-${tier}.gzl"
    local source_tar="$out_dir/sources/${pkg_id}-${version}-source.tar"

    python3 scripts/manifest.py --toml gizlet.toml --target "$target" --tier "$tier" -o "$manifest_tmp"
    python3 scripts/notice.py \
        --base-notice NOTICE.md \
        --flycast-copyright "$flycast_cr" \
        --curl-tar "$curl_tar" \
        --debian-lock third_party/debian/packages.lock.json \
        --libc6-deb "$libc6_deb" \
        -o "$notice_path"
    python3 scripts/pack.py \
        --manifest "$manifest_tmp" \
        --launch "$launch_bin" \
        --rootfs "$rootfs_sqfs" \
        --notice "$notice_path" \
        -o "$gzl_path"
    rm -f "$manifest_tmp"

    python3 scripts/sources.py \
        --repo-root "$ROOT" \
        --prefix "${pkg_id}-${version}" \
        --notice "$notice_path" \
        "${upstream_args[@]}" \
        --relink "$relink_tar" \
        "${deb_src_args[@]}" \
        -o "$source_tar"

    python3 - "$source_tar" "${pkg_id}-${version}" <<'PY'
import sys, tarfile
tar_path, prefix = sys.argv[1], sys.argv[2]
with tarfile.open(tar_path, "r") as tf:
    names = {m.name for m in tf.getmembers()}
for req_prefix in (
    f"{prefix}/upstream/flycast-2.7.tar.gz",
    f"{prefix}/upstream/libchdr-5f82799f.tar.gz",
    f"{prefix}/upstream/asio-d3402006.tar.gz",
    f"{prefix}/upstream/libjuice-77daa8be.tar.gz",
    f"{prefix}/upstream/websocketpp-1b11fd30.tar.gz",
    f"{prefix}/upstream/tinygettext-41572a67.tar.gz",
    f"{prefix}/upstream/tinycmmc-9a51e138.tar.gz",
    f"{prefix}/upstream/rcheevos-3106e6d3.tar.gz",
    f"{prefix}/upstream/googletest-e3978608.tar.gz",
    f"{prefix}/upstream/curl-8.24.0.tar.xz",
    f"{prefix}/debian-source/glibc_",
    f"{prefix}/relink/launch-relink.tar",
):
    assert any(n.startswith(req_prefix) for n in names), f"Missing {req_prefix} in {tar_path}"
print(f"Verified corresponding source bundle contents in {tar_path}")
PY
}

case "$cmd" in
    build)
        build_bazel
        ;;
    test)
        test_bazel
        ;;
    package)
        build_bazel
        package_dist
        ;;
    all)
        test_bazel
        build_bazel
        package_dist
        ;;
    *)
        echo "Usage: $0 [build|test|package|all]" >&2
        exit 2
        ;;
esac
