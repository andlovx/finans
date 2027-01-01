#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 The Finans contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Starts an Android emulator with a phone or a tablet and runs the game on
# it: makes the emulated device the first time, starts the emulator (or
# uses the one already running), waits until it has booted, then builds,
# signs, installs and starts the game with tools/android_install.sh.
#
#     tools/android_emulator.sh [phone|tablet] [--no-install]
#
# phone is a Pixel 8 (emulator-5570), tablet a Pixel Tablet (emulator-5572).
# With --no-install only the emulator starts. Set in the environment:
#     ANDROID_SDK_ROOT  the SDK (default ~/Android/Sdk)
#     EMULATOR_FLAGS    more options for the emulator (say -no-window -no-audio)
# and for the install, what tools/android_install.sh takes (KEYSTORE, KS_PASS).
#
# The emulator draws with the computer's graphics card (-gpu host): with its
# own software drawing, half of every shape on the board is missing.

set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
sdk="${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}"
adb="$sdk/platform-tools/adb"
image="system-images;android-36;default;x86_64"

kind=phone
install=1
for arg in "$@"; do
    case "$arg" in
        phone|tablet) kind="$arg" ;;
        --no-install) install=0 ;;
        *) echo "Usage: $0 [phone|tablet] [--no-install]" >&2; exit 2 ;;
    esac
done
case "$kind" in
    phone)  avd=finans_phone;  device=pixel_8;      port=5570 ;;
    tablet) avd=finans_tablet; device=pixel_tablet; port=5572 ;;
esac
serial="emulator-$port"

# The emulated device, made once.
if ! "$sdk/emulator/emulator" -list-avds | grep -qx "$avd"; then
    if [ ! -d "$sdk/system-images/android-36/default/x86_64" ]; then
        echo "The system image is missing: install it with" >&2
        echo "    $sdk/cmdline-tools/latest/bin/sdkmanager \"$image\"" >&2
        exit 1
    fi
    echo "== Making the $kind ($avd)"
    echo no | "$sdk/cmdline-tools/latest/bin/avdmanager" create avd -n "$avd" -k "$image" -d "$device" >/dev/null
fi

# The emulator, unless it is running already.
if "$adb" devices | awk '{ print $1 }' | grep -qx "$serial"; then
    echo "== The $kind is running ($serial)"
else
    echo "== Starting the $kind ($serial)"
    log="$root/build/emulator-$kind.log"
    mkdir -p "$root/build"
    # -no-snapshot: always boot cold and save no snapshot on exit. A snapshot
    # can bring back a turned screen for the clicks only: the picture stands
    # upright, but the window's clicks land as if it lay on its side.
    # shellcheck disable=SC2086 # EMULATOR_FLAGS holds several options
    nohup "$sdk/emulator/emulator" -avd "$avd" -port "$port" -gpu host -no-boot-anim -no-snapshot \
        ${EMULATOR_FLAGS:-} >"$log" 2>&1 &
    "$adb" -s "$serial" wait-for-device
    for _ in $(seq 180); do
        [ "$("$adb" -s "$serial" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ] && break
        sleep 2
    done
    if [ "$("$adb" -s "$serial" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" != 1 ]; then
        echo "The emulator did not finish starting: see $log." >&2
        exit 1
    fi
    echo "Booted."
fi

if [ "$install" = 1 ]; then
    ANDROID_SERIAL="$serial" "$root/tools/android_install.sh"
fi
