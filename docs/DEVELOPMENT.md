# Development

How to build, test and work on Finans. For what the game is, see the [README](../README.md).

## Building

Requirements: CMake ≥ 3.21, a C++20 compiler, and Qt ≥ 6.5 with the modules
Core, Network, Gui, Qml, Quick, QuickControls2, Svg, LinguistTools (and Test for the tests).

```sh
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/<platform>
cmake --build build/debug -j
ctest --test-dir build/debug --output-on-failure
./build/debug/src/app/finans            # the game
./build/debug/src/server/finans-server  # headless LAN server (--help for options)
```

With a Qt online installer setup, `CMAKE_PREFIX_PATH` is for example
`~/Qt/6.7.2/gcc_64`, `C:/Qt/6.7.2/msvc2019_64` or `~/Qt/6.7.2/macos`. Use
`CMakePresets.json` (`cmake --preset debug`) if Qt is already on your path.

CMake options: `FINANS_BUILD_CLIENT`, `FINANS_BUILD_SERVER`, `FINANS_BUILD_TESTS` (all `ON`).
Server-only builds (`-DFINANS_BUILD_CLIENT=OFF`) need only Qt Core and Network.

## Packaging

`cmake --install build/release --prefix dist` installs the game together with Qt's
libraries and QML imports, using Qt's deploy script (windeployqt / macdeployqt on those platforms).

## Development aids

```sh
finans --demo 4                                    # start a game between 4 computer players
finans --demo 3 --screenshot shot.png --screenshot-delay 5000
```

After changing user-visible strings, refresh the Swedish translation with:

```sh
cmake --build build/debug --target update_translations
python3 tools/fill_sv.py      # add new strings to the SV table in this script first
```

## Repository layout

```
src/core     rules engine, board/cards/securities data model (no GUI, no network)
src/net      framing, connections, client, LAN discovery
src/ai       AI strategy interface, a basic rule-based AI, the AI driver
src/server   GameServer (used in-process by the app and by finans-server)
src/app      QML client: GameController bridge, board layout, QML UI
resources    board/cards/rules data (JSON), marker and building artwork (SVG)
tests        Qt Test unit and integration tests
tools        generators for marker SVGs and Swedish translations
docs         development, architecture, protocol, glossary and rules transcription status
images       photos of the original game (not in git, it is large)
```

See [ARCHITECTURE.md](ARCHITECTURE.md) for how the parts fit together.
