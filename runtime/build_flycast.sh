#!/bin/sh
# Builds Flycast 2.7 (GLES3 + SDL2 + ALSA + static HTTP-only libcurl) and its
# GoogleTest unit-test binary inside the pinned Debian forky sysroot.
set -eu

flycast_bin_out=$1
test_bin_out=$2
test_files_tar_out=$3
copyright_out=$4

src=/tmp/flycast-src
build_dir=/tmp/flycast-build
test_build_dir=/tmp/flycast-test-build
curl_stage=/tmp/curl-stage
rm -rf "$src" "$build_dir" "$test_build_dir" "$curl_stage"
mkdir -p "$src" "$curl_stage"

tar -xf /in/curl-install.tar -C "$curl_stage"
tar -xf /in/flycast.tar.gz --strip-components=1 -C "$src"

unpack_dep() {
    arc=$1
    dest=$2
    rm -rf "$src/$dest"
    mkdir -p "$src/$dest"
    tar -xf "$arc" --strip-components=1 -C "$src/$dest"
}

unpack_dep /in/deps/libchdr.tar.gz core/deps/libchdr
unpack_dep /in/deps/asio.tar.gz core/deps/asio
unpack_dep /in/deps/libjuice.tar.gz core/deps/libjuice
unpack_dep /in/deps/websocketpp.tar.gz core/deps/websocketpp
unpack_dep /in/deps/tinygettext.tar.gz core/deps/tinygettext
unpack_dep /in/deps/tinycmmc.tar.gz core/deps/tinygettext/external/tinycmmc
unpack_dep /in/deps/rcheevos.tar.gz core/deps/rcheevos
unpack_dep /in/deps/googletest.tar.gz core/deps/googletest

if [ -d /in/patches ]; then
    for p in /in/patches/*.patch; do
        [ -f "$p" ] || continue
        patch --batch --fuzz=0 -d "$src" -p1 < "$p"
    done
fi

export PKG_CONFIG_PATH="$curl_stage/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/lib/aarch64-linux-gnu/pkgconfig"

# 1. Production Flycast binary
cmake -S "$src" -B "$build_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$curl_stage/usr" \
    -DCMAKE_DISABLE_FIND_PACKAGE_X11=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Wayland=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Lua=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_MiniUPnPc=TRUE \
    -DCMAKE_C_FLAGS="-march=armv8-a -O2 -ffile-prefix-map=$src/=" \
    -DCMAKE_CXX_FLAGS="-march=armv8-a -O2 -Wno-error=array-bounds -ffile-prefix-map=$src/=" \
    -DCMAKE_EXE_LINKER_FLAGS="-Wl,--as-needed" \
    -DGIT_VERSION=v2.7 \
    -DGIT_HASH=5aa091fde \
    -DUSE_GLES=ON \
    -DUSE_OPENGL=ON \
    -DUSE_VULKAN=OFF \
    -DUSE_HOST_SDL=ON \
    -DUSE_HOST_FREETYPE=ON \
    -DUSE_HOST_LIBZIP=OFF \
    -DUSE_HOST_LIBCHDR=OFF \
    -DUSE_DREAMLINK=OFF \
    -DUSE_ALSA=ON \
    -DUSE_PULSEAUDIO=OFF \
    -DUSE_LIBAO=OFF \
    -DUSE_OSS=OFF \
    -DUSE_OPENMP=OFF \
    -DUSE_BREAKPAD=OFF \
    -DUSE_LUA=OFF \
    -DUSE_DISCORD=OFF \
    -DUSE_LIBCDIO=OFF \
    -DENABLE_CTEST=OFF

cmake --build "$build_dir" --target flycast

cp "$build_dir/flycast" "/out/$flycast_bin_out"
strip --strip-unneeded "/out/$flycast_bin_out"
chmod 755 "/out/$flycast_bin_out"

# 2. GoogleTest unit test binary (built from the same /tmp/flycast-src path so
# FLYCAST_TEST_FILES resolves identically when smoke_test.sh extracts test files).
cmake -S "$src" -B "$test_build_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$curl_stage/usr" \
    -DCMAKE_DISABLE_FIND_PACKAGE_X11=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Wayland=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Lua=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_MiniUPnPc=TRUE \
    -DCMAKE_C_FLAGS="-march=armv8-a -O2 -ffile-prefix-map=$src/=" \
    -DCMAKE_CXX_FLAGS="-march=armv8-a -O2 -Wno-error=array-bounds -ffile-prefix-map=$src/=" \
    -DCMAKE_EXE_LINKER_FLAGS="-Wl,--as-needed" \
    -DGIT_VERSION=v2.7 \
    -DGIT_HASH=5aa091fde \
    -DUSE_GLES=ON \
    -DUSE_OPENGL=ON \
    -DUSE_VULKAN=OFF \
    -DUSE_HOST_SDL=ON \
    -DUSE_HOST_FREETYPE=ON \
    -DUSE_HOST_LIBZIP=OFF \
    -DUSE_HOST_LIBCHDR=OFF \
    -DUSE_DREAMLINK=OFF \
    -DUSE_ALSA=ON \
    -DUSE_PULSEAUDIO=OFF \
    -DUSE_LIBAO=OFF \
    -DUSE_OSS=OFF \
    -DUSE_OPENMP=OFF \
    -DUSE_BREAKPAD=OFF \
    -DUSE_LUA=OFF \
    -DUSE_DISCORD=OFF \
    -DUSE_LIBCDIO=OFF \
    -DENABLE_CTEST=ON

cmake --build "$test_build_dir" --target flycast

cp "$test_build_dir/flycast" "/out/$test_bin_out"
strip --strip-unneeded "/out/$test_bin_out"
chmod 755 "/out/$test_bin_out"

[ -d "$src/tests/files" ] || { echo "missing tests/files" >&2; exit 1; }
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --owner=0 --group=0 --numeric-owner \
    -cf "/out/$test_files_tar_out" -C "$src/tests" files

{
    cat "$src/LICENSE"
    for dep_lic in \
        core/deps/libchdr/LICENSE.txt \
        core/deps/libjuice/LICENSE \
        core/deps/websocketpp/COPYING \
        core/deps/tinygettext/LICENSE.md \
        core/deps/rcheevos/LICENSE \
        core/deps/libzip/LICENSE \
        core/deps/miniupnpc/LICENSE; do
        if [ -f "$src/$dep_lic" ]; then
            echo ""
            echo "================================================================"
            echo "$dep_lic"
            echo "================================================================"
            cat "$src/$dep_lic"
        fi
    done
} > "/out/$copyright_out"
