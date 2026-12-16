#!/bin/sh
# Builds a minimal static HTTP(S)-only libcurl.a against Runtime 1's OpenSSL,
# zlib, and zstd inside the pinned Debian forky sysroot.
set -eu

out_tar=$1
work=/tmp/curl-work
stage=/tmp/curl-stage
rm -rf "$work" "$stage"
mkdir -p "$work" "$stage/usr/share/doc/curl"

tar -xf /in/curl.tar.xz -C "$work"
src=$(find "$work" -mindepth 1 -maxdepth 1 -type d -name 'curl-*' | head -n 1)
[ -n "$src" ] || { echo "missing curl source dir" >&2; exit 1; }

cmake -S "$src" -B "$work/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR=lib/aarch64-linux-gnu \
    -DCMAKE_C_FLAGS="-march=armv8-a -O2 -ffile-prefix-map=$work/=" \
    -DBUILD_SHARED_LIBS=OFF \
    -DBUILD_STATIC_LIBS=ON \
    -DBUILD_CURL_EXE=OFF \
    -DBUILD_TESTING=OFF \
    -DBUILD_LIBCURL_DOCS=OFF \
    -DBUILD_MISC_DOCS=OFF \
    -DENABLE_CURL_MANUAL=OFF \
    -DHTTP_ONLY=ON \
    -DCURL_USE_OPENSSL=ON \
    -DCURL_ZLIB=ON \
    -DCURL_ZSTD=ON \
    -DCURL_BROTLI=OFF \
    -DCURL_USE_LIBPSL=OFF \
    -DCURL_USE_LIBSSH2=OFF \
    -DCURL_USE_LIBSSH=OFF \
    -DCURL_USE_GSSAPI=OFF \
    -DUSE_LIBIDN2=OFF \
    -DUSE_NGHTTP2=OFF \
    -DUSE_NGHTTP3=OFF \
    -DUSE_NGTCP2=OFF \
    -DCURL_DISABLE_LDAP=ON \
    -DCURL_DISABLE_LDAPS=ON \
    -DCURL_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt \
    -DCURL_CA_FALLBACK=ON

cmake --build "$work/build"
DESTDIR="$stage" cmake --install "$work/build"

[ -f "$stage/usr/lib/aarch64-linux-gnu/libcurl.a" ] || { echo "missing libcurl.a" >&2; exit 1; }
[ -f "$stage/usr/include/curl/curl.h" ] || { echo "missing curl.h" >&2; exit 1; }
cp "$src/COPYING" "$stage/usr/share/doc/curl/copyright"

tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --owner=0 --group=0 --numeric-owner \
    -cf "/out/$out_tar" -C "$stage" .
