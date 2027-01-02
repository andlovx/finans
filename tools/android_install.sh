#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the Android APK, aligns and signs it, installs it on the device or
# emulator adb sees and starts it. The build folder must be configured first
# (see "Android" in docs/DEVELOPMENT.md). Saved games stay on the device.
#
#     tools/android_install.sh [build-dir]       # default build/android-x86_64
#
# Set in the environment:
#     KEYSTORE          the keystore to sign with (default ~/.finans/test.keystore)
#     KEY_ALIAS         its key (default: the keystore's only key)
#     KS_PASS           its password; asked for if not set
#     ANDROID_SDK_ROOT  the SDK (default ~/Android/Sdk)
#     ANDROID_SERIAL    which device, when adb sees more than one
#
# Make a keystore once with:
#     mkdir -p -m 700 ~/.finans
#     keytool -genkeypair -keystore ~/.finans/test.keystore -alias test -keyalg RSA -validity 10000

set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="${1:-$root/build/android-x86_64}"
sdk="${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}"
keystore="${KEYSTORE:-$HOME/.finans/test.keystore}"
adb="$sdk/platform-tools/adb"
package=se.finans.game

if [ ! -f "$build/CMakeCache.txt" ]; then
    echo "No configured build in $build: configure it first (docs/DEVELOPMENT.md, \"Android\")." >&2
    exit 1
fi
if [ ! -f "$keystore" ]; then
    echo "No keystore $keystore: make one with" >&2
    echo "    mkdir -p -m 700 $(dirname "$keystore")" >&2
    echo "    keytool -genkeypair -keystore $keystore -alias test -keyalg RSA -validity 10000" >&2
    exit 1
fi
# The newest build tools.
buildtools="$(ls -d "$sdk"/build-tools/*/ 2>/dev/null | sort -V | tail -n 1)"
if [ -z "$buildtools" ]; then
    echo "No build tools in $sdk/build-tools." >&2
    exit 1
fi

# One device, or the one ANDROID_SERIAL names; checked before the build.
if [ -z "${ANDROID_SERIAL:-}" ]; then
    devices="$("$adb" devices | awk 'NR > 1 && $2 == "device" { print $1 }')"
    count="$(printf '%s' "$devices" | grep -c . || true)"
    if [ "$count" -eq 0 ]; then
        echo "No device or emulator: start one first." >&2
        exit 1
    elif [ "$count" -gt 1 ]; then
        echo "More than one device; choose one with ANDROID_SERIAL:" >&2
        printf '    %s\n' $devices >&2
        exit 1
    fi
fi

echo "== Building"
cmake --build "$build" --target finans_make_apk -j"$(nproc)"

unsigned="$build/src/app/android-build/build/outputs/apk/release/android-build-release-unsigned.apk"
aligned="$build/finans-aligned.apk"
signed="$build/finans.apk"

echo "== Signing"
"$buildtools/zipalign" -f -p 4 "$unsigned" "$aligned"
sign=(--ks "$keystore")
[ -n "${KEY_ALIAS:-}" ] && sign+=(--ks-key-alias "$KEY_ALIAS")
[ -n "${KS_PASS:-}" ] && sign+=(--ks-pass env:KS_PASS)
"$buildtools/apksigner" sign "${sign[@]}" --out "$signed" "$aligned"
rm -f "$aligned" "$signed.idsig"

echo "== Installing"
"$adb" install -r "$signed"
"$adb" shell am start -S -n "$package/org.qtproject.qt.android.bindings.QtActivity" >/dev/null
echo "Started $package."
