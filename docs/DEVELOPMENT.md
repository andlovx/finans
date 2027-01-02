# Development

How to build, test and work on Finans. For what the game is, see the [README](../README.md).

## Building

Requirements: CMake ≥ 3.21, a C++20 compiler, and Qt ≥ 6.12 with the modules
Core, Network, Gui, Qml, Quick, QuickControls2, Quick3D, Svg, LinguistTools (and Test for the
tests). Quick3D is an add-on module; it needs ShaderTools as well. Multimedia (an add-on
module too) is optional: with it the game has sounds, without it the game builds and plays
silently, and CMake says so. The build workflow does without it; the release workflow
installs it, so the installers have sounds.

```sh
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=/opt/qt/6.12.1/gcc_64
cmake --build build/debug -j
ctest --test-dir build/debug --output-on-failure
./build/debug/src/app/finans            # the game
./build/debug/src/server/finans-server  # headless LAN server (--help for options)
```

A game on `finans-server` can outlive the server: `--save game.json` saves it whenever a
new turn begins, and `--load game.json` opens its table again, where the players join under
the names they had. Give both to keep one game going across restarts. The file is the
app's save format, so a save can also move between the app's saved games and the server.
Without the options, the host can still save the game from the app's game menu.

With a Qt online installer setup, `CMAKE_PREFIX_PATH` is for example
`~/Qt/6.12.1/gcc_64`, `C:/Qt/6.12.1/msvc2022_64` or `~/Qt/6.12.1/macos`. Use
`CMakePresets.json` (`cmake --preset debug`) if Qt is already on your path.

Tests are predictable: a test plays the same game on every run, whatever ran before it.
Engine tests give their seeds; `tst_network` calls `fairplay::setTestSeed()` before each
test, which fixes everything the server and the clients draw (the server's seed, the fair
play secret and contributions, game ids, seat keys). A new test should do the same, not
depend on a game being long or short by chance.

CMake options: `FINANS_BUILD_CLIENT`, `FINANS_BUILD_SERVER`, `FINANS_BUILD_TESTS` (all `ON`).
Server-only builds (`-DFINANS_BUILD_CLIENT=OFF`) need only Qt Core and Network.

## Packaging

`cmake --install build/package --prefix dist` installs the game and `finans-server` together
with Qt's libraries, plugins and QML imports, using Qt's deploy script (windeployqt /
macdeployqt on those platforms). Qt's own translations are left out: the game's texts are in
its resources.

### Installers

The installers for Linux and Windows are made with Qt Installer Framework (IFW) through
CPack ([cmake/Packaging.cmake](../cmake/Packaging.cmake)). macOS gets a disk image instead
(CPack's DragNDrop), as Mac apps come: it holds `Finans.app` and a link to Applications, to
drag the app onto; it is then `/Applications/Finans.app`, and goes by moving it to the Trash.
They are unsigned for now: Windows SmartScreen warns, and macOS Gatekeeper blocks the app
until it is allowed in System Settings.

```sh
cmake --preset package -DCMAKE_PREFIX_PATH=/opt/qt/6.12.1/gcc_64
cmake --build build/package -j
(cd build/package && cpack)   # Finans-<version>-<linux|windows|macos>.<run|exe|dmg>
```

The `package` preset is a release build without the tests. CPack finds IFW through
`CPACK_IFW_ROOT` or `QTIFWDIR`, or else takes the newest `Tools/QtInstallerFramework/<version>`
beside the Qt in use, where the Qt online installer puts it. On macOS no IFW is needed:
`Finans.app` is signed ad hoc before it goes into the image
([cmake/installer/sign-macos.cmake](../cmake/installer/sign-macos.cmake)), which Apple silicon
needs for ARM64 code; it is still not a developer signature. `finans-server` is always in it,
in `Finans.app/Contents/MacOS`, where the Qt it uses is.

The rest of this section is about the IFW installers of Linux and Windows.

The installer first asks who the game is for (a page of its own,
[cmake/installer/scope.ui](../cmake/installer/scope.ui)). The choice sets the default folder
and where the menu entry goes:

| | All users | Only me |
|---|---|---|
| Linux | `/opt/Finans`, entry in `/usr/local/share/applications` | `~/Finans`, entry in `~/.local/share/applications` |
| Windows | Program Files, shortcut in the shared Start menu | `%LOCALAPPDATA%\Programs`, shortcut in the user's Start menu |

All users needs administrator rights: in the window the installer asks for them (UAC, or a
password) when the folder or the shared menu needs them. It is the default when the installer
runs as administrator or root, otherwise only me. On Windows all users also registers the
uninstaller for the whole machine (IFW's `AllUsers`). `FinansMaintenanceTool`, in the folder,
removes the game again, and asks for the same rights.

It has two components:

- `game`, always: the game and the Qt it needs. Its script
  ([cmake/installer/game.qs](../cmake/installer/game.qs)) makes the choice above and adds
  the Start menu shortcut on Windows and the menu entry (`se.finans.game.desktop`) on Linux;
  the maintenance tool removes them again.
- `server`, if chosen (off by default): `finans-server` for LAN games, which uses the game's
  Qt.

A component left out can only be added by running the installer again: an offline installer
has no repository for the maintenance tool to fetch it from.

A plain `cmake --install` on Linux also puts the menu entry
([src/app/se.finans.game.desktop](../src/app/se.finans.game.desktop)) and the icon in
`share/applications` and `share/icons/hicolor` under the prefix.

The icon is drawn by `tools/make_icon.py` (Pillow) into `resources/icon`: `finans.png` (the
window, the Linux menu and the installer's window), `finans.ico` (the Windows program and
installer, through [src/app/finans.rc](../src/app/finans.rc)) and `finans.icns` (the macOS
app). Run it again after changing the drawing.

The installer has the game's look: the dark dialogs and orange buttons in
[cmake/installer/style.qss](../cmake/installer/style.qss), a watermark down the left of every
page (in place of IFW's list of pages) and a banner behind the page titles. The pictures are
drawn by `tools/make_installer_art.py` (Pillow, with the pieces from `resources/markers`) into
`cmake/installer`, at the wizard's size set in `Packaging.cmake`; run it again after a change.
The welcome on the first page comes from
[cmake/installer/control.qs](../cmake/installer/control.qs), and the last page offers to
start the game.

IFW will not install into a folder that already has an installation, and an offline
installer cannot update one. So when the chosen folder has Finans in it, the same script
offers to remove that installation first with its maintenance tool: without a window for
only me, in the tool's own window for all users (it asks for administrator rights). Settings
and saved games are elsewhere and stay. Only in the window: without one, remove the old
installation first (below).

The installer can also run without a window, which is how it is tried. There the choice is
`AllUsers=true` or `AllUsers=false` (left out: all users as root or administrator), and
all users needs the installer started as root or administrator, since it cannot ask:

```sh
QT_QPA_PLATFORM=minimal ./Finans-0.2.0-linux.run --accept-licenses --default-answer \
    --confirm-command install game server AllUsers=false   # leave out "server" for the game only
QT_QPA_PLATFORM=minimal ~/Finans/FinansMaintenanceTool --default-answer --confirm-command purge
```

`--root <folder>` installs elsewhere. Without a window IFW checks the folder for only me
before the choice is made, so with `AllUsers=true` it refuses while an install for only me
is there; give `--root` then. The window's pages can be clicked through by a
controller script (`--script`, see the IFW documentation), which also runs with QPA minimal.

On Linux the deployed game has the X11 platform plugin (`xcb`) only; under Wayland it runs
through XWayland.

### Releases

The installers for Linux and Windows, the macOS disk image and the Android APK are built by
[.github/workflows/release.yml](../.github/workflows/release.yml), apart from the build
workflow. A version tag starts it:

```sh
git tag v0.2.0 && git push origin v0.2.0
```

The tag must match `VERSION` in `CMakeLists.txt`, or the workflow stops. It builds the
`package` preset with Qt Multimedia (so with sounds) and IFW from the Qt online repository,
makes each installer, and tries it twice, for all users and for only the runner's user:
installs both components without a window, checks the menu entry or shortcut, runs
`finans-server --help` and removes everything again. The disk image it opens as a person
would: `Finans.app` and the Applications link in it, the app copied out, built for Apple
silicon, its ad hoc signature whole, `finans-server --help` from inside it. The APK is for ARM64
phones and tablets, signed with the release key (below); its signature, version and
processor are checked, but it is not started. Then the workflow puts the
four files on a **draft** GitHub Release with generated notes; publish it on GitHub when it
looks right.

Started by hand instead (Actions, "release", "Run workflow"), it builds and tries the
installers and keeps them as the run's artifacts, without a release.

The Linux installer is built on Ubuntu 24.04, so it needs glibc 2.39 or newer.

#### The key for Android

Android installs only signed apps, and updates an app only with one signed by the same key.
So every release must be signed with one key, kept for good: if it is lost, everyone has to
uninstall the game, and lose their saved games, before they can install the next version.
Make it once, apart from the key for testing, and keep a copy of the file and its password
somewhere safe, never in the repository. Both keys are kept in `~/.finans`, a hidden folder
that only you can read:

```sh
mkdir -p -m 700 ~/.finans
keytool -genkeypair -keystore ~/.finans/release.keystore -storetype PKCS12 -alias finans \
    -keyalg RSA -keysize 4096 -validity 10000 -dname "CN=Finans"
base64 -w0 ~/.finans/release.keystore    # the text for the secret ANDROID_KEYSTORE
```

The name (`CN`) can be read by anyone who has the APK. On GitHub, under the repository's
Settings → Secrets and variables → Actions, add two repository secrets:

- `ANDROID_KEYSTORE`: the text that `base64` printed.
- `ANDROID_KEYSTORE_PASSWORD`: the keystore's password.

Without them the workflow builds the APK but does not keep it: the run warns, and the release
has only the other three files. The step "Check the APK" logs the certificate's SHA-256,
which must be the same in every release.

#### Downloading and trying a release

The files are `Finans-<version>-linux.run`, `Finans-<version>-windows.exe`,
`Finans-<version>-macos.dmg` and `Finans-<version>-android.apk`. They are found in two places on GitHub:

- **The draft release** (a tag): under Releases, the draft "Finans 0.2.0" has them as its
  assets. Only those with write access to the repository see a draft. Once they look right,
  edit the release and choose "Publish release"; then anyone can download them.
- **The run's artifacts** (any run, also one started by hand): under Actions, "release", the
  run's page lists `installer-Linux`, `installer-Windows`, `installer-macOS` and
  `installer-Android` under Artifacts, each a zip with the file. GitHub keeps them for 90 days.

The installers are not signed yet, so each system warns first:

- **Linux**: make it executable and run it:
  `chmod +x Finans-0.2.0-linux.run && ./Finans-0.2.0-linux.run`.
- **Windows**: SmartScreen says "Windows protected your PC": choose "More info", then
  "Run anyway".
- **macOS**: open the disk image and drag `Finans.app` onto Applications. Gatekeeper stops
  the game the first time it is opened: in System Settings, Privacy & Security, choose "Open
  Anyway". Or take away the quarantine before opening the disk image:
  `xattr -dr com.apple.quarantine Finans-0.2.0-macos.dmg`.

On **Android**, open the APK on the phone and allow the browser or file manager to install
apps when asked (on a Samsung phone Auto Blocker stops it, see "A phone of your own"). A
Finans installed with `tools/android_install.sh` has another key and must be uninstalled
first, which removes its saved games.

What to try:

- Install both for all users (it asks for administrator rights) and for only me.
- Install with and without the server.
- Start the game from the menu (the Start menu on Windows, Applications on macOS), and check
  that the sounds play.
- Remove it with `FinansMaintenanceTool` in the installed folder, or on Windows under
  installed apps, and check that the folder and the menu entry are gone. On macOS move
  `Finans.app` to the Trash.
- On macOS, a Finans from the installer of 0.1.6 and older is in `/Applications/Finans`
  (or `~/Applications/Finans`): remove it with the `FinansMaintenanceTool` in that folder
  before dragging in the new one.

## Android

The game builds for Android as an APK (`se.finans.game`, named Finans). Only the game is
built: the server and the tests are left out, and so are the install rules and the
installers. Finans with Android is numbered 0.2.x. The APK takes its version from
`CMakeLists.txt`, and its version code is major × 10000 + minor × 100 + patch (0.2.0 is 200).

Requirements:

- Qt for Android (`android_x86_64` for the emulator, `android_arm64_v8a` for phones), the same
  version as the desktop Qt, which the build uses for its host tools. Add Quick3D,
  ShaderTools and Multimedia for Android as on the desktop.
- The Android SDK: platform-tools, a platform (android-37), build-tools and the emulator.
- The NDK that Qt was built with: r30 (30.0.16248370) for Qt 6.12.1. With r29 the app stops
  at start with `cannot locate symbol "_ZNSt6__ndk113__hash_memory"` in libQt6Multimedia.

```sh
/opt/qt/6.12.1/android_x86_64/bin/qt-cmake -S . -B build/android-x86_64 -G Ninja \
    -DCMAKE_MAKE_PROGRAM=/opt/qt/Tools/Ninja/ninja -DCMAKE_BUILD_TYPE=Release \
    -DQT_HOST_PATH=/opt/qt/6.12.1/gcc_64 \
    -DANDROID_SDK_ROOT=$HOME/Android/Sdk \
    -DANDROID_NDK_ROOT=$HOME/Android/Sdk/ndk/30.0.16248370 \
    -DFINANS_BUILD_SERVER=OFF -DFINANS_BUILD_TESTS=OFF
cmake --build build/android-x86_64 --target finans_make_apk -j
```

`-DCMAKE_MAKE_PROGRAM` points at the Ninja that Qt's installer puts in `/opt/qt/Tools/Ninja`;
leave it out if Ninja is on the path. The release APK is
`build/android-x86_64/src/app/android-build/build/outputs/apk/release/android-build-release-unsigned.apk`:
align and sign it before installing it, with a keystore of your own:

```sh
BT=$HOME/Android/Sdk/build-tools/37.0.0
$BT/zipalign -f -p 4 android-build-release-unsigned.apk finans-aligned.apk
$BT/apksigner sign --ks ~/.finans/test.keystore --out finans.apk finans-aligned.apk
adb install -r finans.apk
adb shell am start -n se.finans.game/org.qtproject.qt.android.bindings.QtActivity
```

`tools/android_install.sh` does all of this: it builds, signs with `~/.finans/test.keystore`
(or `KEYSTORE`), installs and starts the app on the device or emulator that adb sees (or
the one `ANDROID_SERIAL` names). The saved games stay on the device.

The app's name, icon, version and the permission for LAN games are set in
`src/app/CMakeLists.txt`. The launcher icons in `src/app/android/res` come from
`tools/make_icon.py`, together with the desktop icons.

### The emulator

An emulator with a tablet (Pixel Tablet) and one with a phone (Pixel 8) cover the two
layouts. `tools/android_emulator.sh` runs the game on one:

```sh
tools/android_emulator.sh            # the phone (emulator-5570)
tools/android_emulator.sh tablet     # the tablet (emulator-5572)
```

It makes the emulated device the first time (it needs the system image
`system-images;android-36;default;x86_64`), starts the emulator in a window or uses the
one already running, waits until it has booted and then runs `tools/android_install.sh`
on it. Run it again after a change. `--no-install` only starts the emulator;
`EMULATOR_FLAGS` passes more options to it. The script boots the emulator cold every time
(`-no-snapshot`): started from a saved snapshot, the clicks in its window can land as if
the screen were turned on its side, even though the picture stands upright.

The emulator has to draw with `-gpu host`: with `swiftshader_indirect` half of every
shape is missing. Without a window (`-no-window`), drive it with `adb shell input tap X Y` and
`adb shell input keyevent 4` (Back), and take screenshots with
`adb exec-out screencap -p > shot.png`. To turn it:

```sh
adb shell settings put system accelerometer_rotation 0
adb shell settings put system user_rotation 1   # 0 upright, 1 sideways
```

On the emulator a LAN game can be joined from the desktop through `adb forward tcp:46454
tcp:45454`, with the desktop app joining 127.0.0.1 port 46454.

### A phone of your own

Phones have ARM chips: build with Qt's `android_arm64_v8a` in a build folder of its own.
The configure command is the one above with that kit:

```sh
/opt/qt/6.12.1/android_arm64_v8a/bin/qt-cmake -S . -B build/android-arm64 -G Ninja \
    -DCMAKE_MAKE_PROGRAM=/opt/qt/Tools/Ninja/ninja -DCMAKE_BUILD_TYPE=Release \
    -DQT_HOST_PATH=/opt/qt/6.12.1/gcc_64 \
    -DANDROID_SDK_ROOT=$HOME/Android/Sdk \
    -DANDROID_NDK_ROOT=$HOME/Android/Sdk/ndk/30.0.16248370 \
    -DFINANS_BUILD_SERVER=OFF -DFINANS_BUILD_TESTS=OFF
```

On the phone, tap Settings → About phone → Build number seven times to get the developer
options, and there turn on USB debugging. On a Samsung phone (One UI 6 and later) USB
debugging is greyed out while Auto Blocker is on, which also stops apps from outside the
stores: turn it off in Settings → Security and privacy → Auto Blocker (or under More
security settings), and back on after testing if you like. The installed game keeps
working then, but a new build needs it off again. Connect the phone by USB, run `adb devices` and allow
the computer on the phone. Listed as `unauthorized`, the question on the phone is still
open; as `no permissions`, Linux does not let your user reach the device (a udev rule, or
the `plugdev` group, fixes that). Without a cable, Android 11 and later pair over Wi-Fi
(Wireless debugging → Pair device with pairing code):

```sh
adb pair <ip>:<pair-port>     # asks for the code the phone shows
adb connect <ip>:<port>
```

Then build, install and start it with the script, naming the device with `ANDROID_SERIAL`
if an emulator runs too:

```sh
tools/android_install.sh build/android-arm64
```

Android warns about an app that does not come from the Play Store; allow it. For a LAN
game the phone and the computer have to be on the same Wi-Fi. The app's log:

```sh
adb logcat --pid=$(adb shell pidof se.finans.game)
```

### What is different on Android

- The windows fill the screen. The menu window's pages are cards on the table, as on the
  desktop, scaled down when the screen is small; the rules open over the menu, not in a
  window of their own.
- A phone is Android on a screen less than 600 wide on its short side (`Theme.phone`). There
  the menu and the start pages fill the screen at full size and turn with the phone (a
  narrow page puts a seat or a save on two lines), the game is held sideways
  (`ScreenOrientation`) and full screen, with the board in "Fill window" and no status bar
  to begin with, the dialogs have less padding and a
  larger close button, and the side panel's player cards are
  shorter.
- Back goes back a page, closes a dialog, leaves the lobby, or asks whether to leave the
  game.
- No key hints in the game menu, and "×" for the close buttons: Android's fonts have no "✕".
- The window has no multisampling: with it, a dialog with a clipped list in it (the bank,
  the game menu) was left mostly undrawn.
- The board's pictures have no mipmaps: on the emulator making them failed
  (`GL_INVALID_OPERATION`), and the pictures were then not drawn at all.
- While hosting a LAN game the app holds Wi-Fi's multicast lock
  (`CHANGE_WIFI_MULTICAST_STATE`), or the players' searches would not reach it.

## Development aids

```sh
finans --demo 4                                    # start a game between 4 computer players
finans --demo 3 --screenshot shot.png --screenshot-delay 5000
finans --demo 4 --step                             # follow the game one action at a time
```

The demo gives each computer player a random level. With `--step`, computer players in games
the app hosts decide each action and then wait: a bar over the board says what comes next
("AI 2: buy Kyrkogatan"), and **Next** (or N) carries it out once the board has shown the
last one. Use it with the Events tab or `--log-file` to check a game against the rules. Without a display (over SSH, in CI),
run with `QT_QPA_PLATFORM=offscreen` to take screenshots. Offscreen, Qt Quick draws in
software, and the 3D board then falls back to the flat board with pictures of the pieces.
To see the 3D board, also set `QT_QUICK_BACKEND=rhi QSG_RHI_BACKEND=opengl`; that needs
OpenGL, for instance through an X display in `DISPLAY`.

The pictures of the pieces and the buildings in `resources/markers` are rendered from their
3D models (`src/app/qml/board/pieces`). After changing a piece, a building or a colour, render
them again:

```sh
QT_QUICK_BACKEND=rhi QSG_RHI_BACKEND=opengl QT_QPA_PLATFORM=offscreen \
    build/debug/src/app/finans --render-markers resources/markers
```

Each piece gets a folder named by its id, holding a glossy side view, `side.png`, for player
cards, the lobby and dialogs. The others are for the flat board, used when the 3D board is
turned off or cannot be had (the software renderer): `top.png`,
seen from straight above and turned to the piece's heading on the flat board, and `e.png`,
`s.png`, `w.png` and `n.png`, seen from 52 degrees above heading right, down, left and up, on
the tilted board. The folder `buildings` holds the houses, shops and factories built on the
plots, in the colours of the original box (green, red and black; `Theme.buildingColor`), for
the flat board: `house_e.png` to `house_n.png` and the same for
`shop` and `factory`, seen from 52 degrees above for the tilted board, and `house_top.png`
and the others from straight above for the flat one, where only the roofs show. Who owns a
plot shows in the frame round it.
`MarkerStudio.qml` takes them all.

User-visible strings use `qsTr` (QML) or `tr` (C++) with English source text. After
changing them, refresh the translations with:

```sh
cmake --build build/debug --target update_translations
python3 tools/fill_translations.py   # add new strings to tools/translations/<code>.py first
```

It fills `src/app/i18n/finans_<code>.ts` from the `TEXTS` table in
`tools/translations/<code>.py` and lists any string still untranslated.

The game's languages are listed in `languages()` in `src/core/localtext.cpp`, each with its
code and its name in itself (for the menus). The game data in `resources/data` holds only
numbers and rules; its texts (square names and notes, deed names and texts, card titles and
texts, company names, the texts on the free share and bond) are in one file per language,
`resources/data/texts/<code>.json`, by section (`squares`, `deeds`, `finanstidningen`,
`borstips`, `companies`, `shares`, `bonds`), then square number or id. `sv.json` is
the original's print. `LocalText` reads them and falls back to English, then Swedish.
`tst_board` checks that every text is there in every language. To add a language:

1. Add it to `languages()`.
2. Write `resources/data/texts/<code>.json` (copy `en.json`) and add it to the resources in
   `src/core/CMakeLists.txt`. A soft hyphen (`\u00ad`) marks where the board may break a
   long word (`"Ota pörssi\u00advinkki"`); the rest of the game does not show it.
3. Add `src/app/i18n/finans_<code>.ts` to `TS_FILES` in `src/app/CMakeLists.txt`, build
   `update_translations`, write `tools/translations/<code>.py` and run
   `tools/fill_translations.py`.
4. Translate the rules into `resources/rules/rules_<code>.md` and add it to the resources in
   `src/app/CMakeLists.txt`.

### Game log

Both `finans` and `finans-server` take `--log-file <file>`. The game server then appends
one JSON object per line (JSON Lines) to that file: what players did and what happened as
a result. In the app this covers games it hosts, local or LAN; a client that joins someone
else's game writes nothing. Every record has `time` (UTC, ISO 8601) and `kind`:

| `kind` | Other fields |
|--------|--------------|
| `server` | `message`: the same status lines the server prints (listening, connections, joins) |
| `gameStarted` | `seed`, `rules`, `players` (`name`, `marker`, `ai`), and with fair play `dice`. Passing the seed to `finans-server --seed` gives the same dice and cards if the same moves are made; with fair play (no `--seed`) they come from `dice` instead, the hex seed given to `GameEngine::reseed()` |
| `gameResumed` | As `gameStarted`, with `save` (the engine's save) for `rules` |
| `fairPlay` | `secret`: the server's secret, shown when the game is over (see "Fair play" in [PROTOCOL.md](PROTOCOL.md)) |
| `command` | `command`: a player action (`command`, `player`, `args`), from people and computer players alike. Written before the events it causes |
| `rejected` | `command` and `error`: an action that was refused, such as a roll out of turn |
| `event` | `event`: a game event exactly as the server broadcasts it (see [PROTOCOL.md](PROTOCOL.md)) |

The file is appended to, so several games can share one file; each starts with a `gameStarted`
record. For example, to list the event types of a game: `jq -r 'select(.kind=="event") | .event.type' game.jsonl`.

## Computer players and the arena

A computer player has a level: `easy` (BasicAi with careless slips), `normal` (BasicAi),
`hard` (NeuralAi, a trained value network) or `expert` (NeuralAi looking ahead over the
dice). `ai::createAi()` in `src/ai/levels.cpp` makes the strategy for a level; the
strategies live in `src/ai/strategies`. Hard and Expert are only offered when their
networks, `resources/ai/hard.json` and `expert.json`, are built in (Expert falls back to
Hard's network). To see how the levels compare, play them against each other:

```
build/debug/src/arena/finans-arena --players easy,normal,normal --games 2000
```

Seats rotate from game to game and every game has its own seed (`--seed` gives the first),
so a run can be repeated. It prints each player's win rate with a 95 % margin, how the
games ended, and any command the engine refused (exit code 1). Build in Release for speed:
2 000 three-player games take about 45 s.

For players that look ahead, the engine gives `clone()` (a copy to try commands on; made
for a player it shuffles the decks again and drops the others' sealed bids, so it knows no
more than that player) and `legalCommands()` (everything a player may send now, with a
few representative amounts for bids and the bank). `ai::FeatureEncoder` turns a position
into a fixed-length list of numbers seen from one player, the input of a neural network.
In Release, copying, applying a command and encoding the result takes about 25 µs.

### Hard, Expert and finans-train

`ai::ValueNetwork` is a small network (the features, 64 tanh units, a sigmoid) that
estimates a player's chance of winning from a position. `NeuralAi` tries every legal
command on a copy of the game (a throw of the dice on four sampled throws) and rates the
position after it. It plays what BasicAi would play unless another command rates better
by a margin (0.03): the network only has to improve on sound play where it is sure, and
need not judge every odd line well. Business has to beat rolling or ending the turn by a
little, at most 12 business commands are made in a turn, and a mortgage, redemption,
deposit or withdrawal is never undone in the same turn, so it cannot go round in circles.
The game lends at any time, but Hard and Expert only mortgage when a payment needs it (a
debt, or a ticket, bond or bail they choose): a loan to buy as well made Expert weaker
(see below).

Expert also looks over the dice. Of the commands within 0.05 of the best rating it takes
the best three and BasicAi's command, and plays each out eight times: random throws,
everyone continuing as BasicAi until Expert is about to throw again. The network rates
where each play-out ends, and all commands share the same throws. Expert keeps BasicAi's
command unless another averages 0.01 better. A move takes 1–2 ms in Release, about 20 ms
in a debug build. Its network is Hard's trained longer (see below). Neither part is
enough alone: the longer-trained network without the look-ahead only ties Hard (49.5 %),
and the look-ahead with Hard's network wins 54 % (measured with the first networks).

`finans-train` trains a network by self-play with TD(λ): each iteration plays a batch of
2–4 player games in parallel (most seats the network, a quarter rule-based), records the
positions, moves each estimate towards a blend of the later estimates and the result,
and every few iterations plays Hard against Normal, keeping the best network. The first
iterations (`--warmup`) learn from rule-based games only. Build it in Release:

```
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/qt/6.12.1/gcc_64 \
      -DFINANS_BUILD_CLIENT=OFF -DFINANS_BUILD_TESTS=OFF
cmake --build build/release -j16 --target finans-train finans-arena
build/release/src/train/finans-train --iterations 160 --warmup 10 --out run1.json
build/release/src/train/finans-train --init run1.json --iterations 80 --eval-games 400 --out hard.json
build/release/src/arena/finans-arena --players hard,normal --games 2000 --threads 16 --network hard.json
```

`--help` lists the other settings (games per iteration, λ, learning rate, exploration,
threads, seed). With 16 threads the two runs above take about an hour and a half; copy the
result to `resources/ai/hard.json` and rebuild. The bundled network was trained exactly that
way. Expert's network went on from it with a lower learning rate and larger batches, keeping
the network that beats Hard best (`--rival`) rather than Normal (under three hours), then
went to `resources/ai/expert.json`:

```
build/release/src/train/finans-train --init resources/ai/hard.json --rival resources/ai/hard.json \
      --iterations 200 --games 128 --lr 0.005 --eval-games 400 --seed 11 --out expert.json
build/release/src/arena/finans-arena --players expert,hard --games 1500 --threads 16 --expert-network expert.json
```

Both networks were trained again on 2026-12-15, after site permits were limited to buying
before the throw and the Börstips on square 1 to players coming round; retrain them whenever
the rules change. Expert's network was trained again on 2026-12-16 against Hard, to make
the step from Hard to Expert clearer. The networks were kept when the players began to
borrow for tickets, bonds and bail (2026-12-20), and when loans were limited to paying (a house
rule, 2026-12-20, see RULES.md): the arena showed no loss. They were kept again when loans
became free at any time except on what was bought or built that turn (2026-12-23), with Hard
and Expert borrowing only to pay; on seeds 700001 and up, Hard beat Normal in 66.8 % ± 2.1
(67.8 % ± 2.0 just before the change), Expert beat Normal in 81.3 % ± 2.4 and Hard in
73.6 % ± 2.2. Letting them borrow freely cost Expert 7 points against Normal, and
letting Expert borrow to buy on the bank squares cost it 6 points against Hard (67.9 % ±
2.4). Hard trained on for 80 iterations under the new rule did no better (66.4 %).
They were kept once more after the rule changes of 2026-12-24 to 2026-12-27 (building only
on the plots of the latest throw, and with loans when the cash is short; entrance also when the
owner lands; debts paid from the deposit only where it may be withdrawn; the site permits;
undoing a bank purchase until the throw), with the features unchanged. On 2027-01-01, on the
same seeds, Hard beat Normal in 68.4 % ± 2.0 (2 000 games), Expert beat Normal in 79.5 % ±
2.5 (1 000) and Hard in 71.3 % ± 2.3 (1 500): within the margins of the table below, Expert
against Normal at their edge.
Hard and Expert now also pick bonds by their chance in the draws. Arena results from 2026-12-21, on seeds 700001 and up (2 dice,
win rate with 95 % margin):

| Players | Games | Results |
| --- | --- | --- |
| hard, normal | 2 000 | Hard 69.3 % ± 2.0, Normal 28.7 % |
| hard, normal, normal | 2 000 | Hard 54.8 % ± 2.2, Normal 21.3 % and 21.4 % |
| hard, hard, normal, normal | 2 000 | Hard 31.8 % and 34.1 %, Normal 16.4 % and 15.2 % |
| expert, normal | 1 000 | Expert 82.7 % ± 2.3, Normal 15.9 % |
| expert, normal, normal | 1 000 | Expert 70.2 % ± 2.8, Normal 14.0 % and 13.4 % |
| expert, hard | 1 500 | Expert 73.3 % ± 2.2, Hard 24.9 % |
| expert, hard, normal | 1 000 | Expert 62.2 % ± 3.0, Hard 26.0 %, Normal 9.1 % |

For comparison, Easy wins 41 % heads-up against Normal.

## Sounds

`tools/make_sounds.py` synthesizes every sound into `resources/sounds/*.wav` (sine tones with
a few partials, filtered noise and envelopes; the standard library only, and the same seed
gives the same files), so nothing is borrowed or licensed. Run it with `python3 -B` after
changing a sound and commit the WAV files.

`Sounds` (src/app/sounds.h, a QML singleton) plays them by name and keeps the on/off setting
(game menu → Settings → Sounds, key M; on by default). `GameController::soundFor` picks the
sound for an event and sends it as `soundCue`; BoardView tells it in its timeline, so it is
heard when the board shows the event (a card as it is drawn, rent as the piece arrives). The
dice are heard as they roll. The sounds:

| Sound | Events |
| --- | --- |
| dice | a throw |
| turn | the turn of a player at this computer |
| buy | a plot, share, bond, ticket or Koncernen bought |
| build | a building |
| deal | a loan, repayment, sale to the bank, deposit or withdrawal |
| pay | money from one player to another (rent, entrance, ...) |
| card | a Finanstidningen or Börstips card drawn |
| prison / free | to prison; kept out by a card |
| prize | an auction won, a bond prize, a card sold |
| bankrupt / fanfare | a player bankrupt; the game won |

On the offscreen platform (tests, screenshots) nothing plays.

On Linux the game asks Qt Multimedia for its PulseAudio backend (`QT_AUDIO_BACKEND=pulseaudio`,
unless the variable is set already). Qt 6.12's PipeWire backend, the default where a
PipeWire server runs, hung the game while the sounds played, with the terminal filling with
"QSocketNotifier: Invalid socket ... disabling". PipeWire serves PulseAudio clients too.

Sound that goes wrong is turned off for the rest of the run, so that it cannot hold up
the game (`Sounds`): a sound that fails to load or play, a warning from Qt Multimedia
(`qt.multimedia.*`), or a "QSocketNotifier: Invalid socket" line, of which only the first
is printed. The terminal says why ("Sounds are off for the rest of this run: ..."), and
the sound item leaves the game menu. The next run tries again.

## Dialogs

Decided 2026-12-08: every dialog and panel has one look, that of the player's assets
popup. That covers the popups over the board, confirmations, the winner box, and the
panels of the start pages (main menu, new game, join, lobby).

- **Frame:** `controls/DialogBackground.qml`, a dark, slightly see-through surface
  (`Theme.surface`) with rounded corners. Its border is a thin `Theme.surfaceBorder`
  edge, or 3 pixels wide in the dialog's `accent` (the winner's dialog; About, Rules and
  Controls in `Theme.accent`, with the Finans icon and their headings in the accent too). A dialog that
  belongs to a player (assets, auctions, choices) shows the player's colour only in the
  rule below its header, with `accentFrame: false`. `opaque: true` for long text (the rules).
- **Base:** a popup is a `controls/FinansDialog.qml`. It puts the content in a column
  inside the frame, with `Theme.dialogPadding` (24 px, 16 on a phone) all round. It also draws the
  header: an optional picture (a player's marker), the title, a subtitle, an optional
  badge, buttons of the dialog's own (`actions`, such as the rules' `SearchButton`), a
  close button (`closable`) and a rule in the `accent` colour. Its children go
  below the header. It is centred and modal unless told otherwise (`centred`, `modal`,
  `draggable`). A dialog is never taller than the window: below the header, the
  content scrolls when it does not fit (a phone held sideways). On Android, Back closes
  a dialog that has a close button. The start pages' panels use the same padding; on a
  phone they fill the screen (`controls/PageCard.qml`).
- **Motion:** a dialog fades in as it opens (150 ms) and out as it closes (120 ms),
  without growing or moving. New content in an open dialog fades in over the old,
  which fades out where it was (`swap`, 220 ms), as when the corner panel shows
  another square or the assets switch player. When a player's assets and the bank
  open together, the one already open glides aside (250 ms, `SidePanel`); a dialog
  dragged by its header never animates. On a phone the two share one frame beside the
  side panel instead: the one asked for comes on top, the other keeps its state under it,
  and closing closes the frame.
- **Text:** `Theme.surfaceText` (light) and `Theme.surfaceTextDim`; problems in
  `Theme.surfaceNegative`. No dark text on light paper.
- **Buttons:** `FinansButton`. The main action uses the accent, going back or leaving
  uses `Theme.buttonNeutral`.
- **Inputs:** `FinansTextField`, `FinansComboBox` and `FinansSpinBox` (decided
  2026-12-18), shaped like `FinansButton`: as tall (40 px), as round, a dark fill
  (`controls/FieldBackground.qml`) and an accent edge while in use. A combo box's list is a
  dark rounded panel; a list with entries of its own uses `FinansComboDelegate` (see the
  marker list of the new game page, which dims pieces taken). The chat field in the side
  panel is a smaller one of the same look.
- **Other Qt controls** take their colours from the dark palette that
  `controls/FinansWindow.qml` sets on every window. Don't give them light colours of their own.
- **Yes/no questions:** `controls/ConfirmDialog.qml`. Qt's standard buttons have no
  Swedish translation.
- **Behind a dialog:** a modal dialog darkens the whole window (`Overlay.modal: Shade {}`).
  One that leaves the game usable darkens only the board (`BoardView.dimmed`): the bank, the assets, the auction, a choice and a debt, so that the side panel, the assets and the squares can be looked at while deciding.
- **Exception:** things that show a piece of the original game keep its printed colours.
  That means the board itself. The drawn Finanstidningen and Börstips
  cards are dialogs like the others (since 2026-12-21), with the deck's colour (the
  newspaper's orange, the tips' pink) as the accent, as in the deck browser; so is the
  headline in the side panel.

## License headers

Every source file (C++, QML, CMake, Python) starts with two SPDX lines, after a `#!`
line if there is one:

```cpp
// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later
```

Use `#` instead of `//` in CMake and Python. JSON data, translations and the font carry
no header; see "License" in the README for what the GPL does not cover.

## Repository layout

```
src/core     rules engine, board/cards/securities data model (no GUI, no network)
src/net      framing, connections, client, LAN discovery
src/ai       computer players: strategy interface, skill levels, the AI driver, features
src/ai/strategies  the strategies themselves (rule-based BasicAi, CarelessAi for Easy, NeuralAi for Hard and Expert)
src/server   GameServer (used in-process by the app and by finans-server)
src/arena    finans-arena: plays computer levels against each other
src/train    finans-train: trains the networks of Hard and Expert by self-play
src/app      QML client: GameController bridge, board layout, QML UI
resources    board/cards/rules data (JSON), pictures of the pieces (PNG), building artwork (SVG), sounds (WAV), the AI networks, the icon
cmake        the installers (CPack and Qt Installer Framework)
.github      the workflows: build and test on every push, the installers and the APK on a version tag
tests        Qt Test unit and integration tests
tools        generators for the house SVGs, the sounds and the icon, and the translations of the screen text
docs         development, architecture, protocol, glossary and rules transcription status
images       photos of the original game (not in git, it is large)
```

See [ARCHITECTURE.md](ARCHITECTURE.md) for how the parts fit together.
