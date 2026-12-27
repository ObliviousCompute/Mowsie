#!/usr/bin/env bash
# Android ARM64, API 24. Run once before Gradle sync. No host library fallback.
set -euo pipefail
: "${ANDROID_HOME:?Set ANDROID_HOME to the installed Android SDK}"
export ANDROID_NDK_ROOT="$ANDROID_HOME/ndk/29.0.14206865"
tool="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin"
test -x "$tool/aarch64-linux-android24-clang" || { echo "Install NDK 29.0.14206865 first." >&2; exit 1; }
export PATH="$tool:$PATH"
work="${MOWSIE_ANDROID_BUILD:-$HOME/.cache/mowsie-android}"
mkdir -p "$work"; cd "$work"
dest="$PWD/deps/arm64-v8a"
jobs="${JOBS:-6}"
fetch() {
  local archive="$1.tar.gz"
  test -f "$archive" || curl --fail --location --retry 2 "$2/$archive" -o "$archive"
  echo "$3  $archive" | sha256sum --check
  tar -xzf "$archive"
}
if [[ ! -f "$dest/lib/libcrypto.a" ]]; then
  fetch openssl-3.5.10 https://github.com/openssl/openssl/releases/download/openssl-3.5.10 \
    809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
  (
    cd openssl-3.5.10
    ./Configure android-arm64 -D__ANDROID_API__=24 no-shared no-tests no-apps no-module no-engine \
      --prefix="$dest" --libdir=lib
    make -j"$jobs" build_generated
    make -j"$jobs" libcrypto.a
    mkdir -p "$dest/include" "$dest/lib"
    cp -rL include/openssl "$dest/include/"
    cp libcrypto.a "$dest/lib/"
  )
fi
if [[ ! -f "$dest/lib/libsodium.a" ]]; then
  fetch libsodium-1.0.23 https://download.libsodium.org/libsodium/releases \
    7a43b97568d3a6b6dbfe1ccef8f13a7a0a04d8ec06499c0353014d5bfe47adf4
  (
    cd libsodium-1.0.23
    CC=aarch64-linux-android24-clang AR=llvm-ar RANLIB=llvm-ranlib STRIP=llvm-strip \
      CFLAGS="-O2 -fPIC" ./configure --host=aarch64-linux-android --prefix="$dest" \
      --disable-shared --enable-static --disable-pie
    make -j"$jobs" install
  )
fi
