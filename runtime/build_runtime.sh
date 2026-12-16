#!/bin/sh
# Assembles runtime.sqfs containing:
#   bin/launch
#   usr/lib/flycast/flycast
#   usr/share/doc/{flycast,curl}/copyright
#   empty mountpoints and /etc placeholders for private namespace runtime
# STRICTLY EXCLUDES all Runtime 1 system libraries (libc6, Mesa, ALSA, libSDL2*,
# libfreetype, libpng16, libssl/libcrypto, libstdc++6, libgcc_s, zlib, libzstd, libudev).
set -eu

out_sqfs=$1
root=/tmp/rt-root
curl_stage=/tmp/rt-curl
rm -rf "$root" "$curl_stage"
mkdir -p "$root/bin" \
    "$root/usr/lib/flycast" \
    "$root/usr/share/doc/flycast" \
    "$root/usr/share/doc/curl" \
    "$root/dev" "$root/proc" "$root/sys" "$root/run" "$root/save" "$root/game" \
    "$root/home" "$root/media" "$root/mnt" "$root/lib" "$root/etc/ssl/certs" \
    "$root/data/device/runtime/1" \
    "$curl_stage"
chmod 1777 "$root/tmp" 2>/dev/null || { mkdir -m 1777 "$root/tmp"; }

install -m 0755 /in/launch "$root/bin/launch"
install -m 0755 /in/flycast "$root/usr/lib/flycast/flycast"

tar -xf /in/curl-install.tar -C "$curl_stage"
cp "$curl_stage/usr/share/doc/curl/copyright" "$root/usr/share/doc/curl/copyright"
cp /in/flycast.copyright "$root/usr/share/doc/flycast/copyright"

# Configuration stubs for Runtime 1 & bind mounts inside the namespace.
cat <<'EOF' > "$root/etc/ld.so.conf"
/data/device/runtime/1/lib
EOF
: > "$root/etc/asound.conf"
: > "$root/etc/resolv.conf"
: > "$root/etc/ssl/certs/ca-certificates.crt"

# Hard guard: zero duplicate Runtime 1 system libraries inside runtime.sqfs.
forbidden=$(find "$root" \( \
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
    echo "Forbidden duplicate system libraries in runtime.sqfs:" >&2
    echo "$forbidden" >&2
    exit 1
fi

epoch=$SOURCE_DATE_EPOCH
unset SOURCE_DATE_EPOCH
mksquashfs "$root" "/out/$out_sqfs" -comp zstd -noappend -no-xattrs -all-root \
    -all-time "$epoch" -mkfs-time "$epoch" -no-progress -quiet
