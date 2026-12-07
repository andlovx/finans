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

### Game log

Both `finans` and `finans-server` take `--log-file <file>`. The game server then appends
one JSON object per line (JSON Lines) to that file: what players did and what happened as
a result. In the app this covers games it hosts, local or LAN; a client that joins someone
else's game writes nothing. Every record has `time` (UTC, ISO 8601) and `kind`:

| `kind` | Other fields |
|--------|--------------|
| `server` | `message`: the same status lines the server prints (listening, connections, joins) |
| `gameStarted` | `seed`, `rules`, `players` (`name`, `marker`, `ai`). Passing the seed to `finans-server --seed` gives the same dice and cards if the same moves are made |
| `command` | `command`: a player action (`command`, `player`, `args`), from people and computer players alike. Written before the events it causes |
| `rejected` | `command` and `error`: an action that was refused, such as a roll out of turn |
| `event` | `event`: a game event exactly as the server broadcasts it (see [PROTOCOL.md](PROTOCOL.md)) |

The file is appended to, so several games can share one file; each starts with a `gameStarted`
record. For example, to list the event types of a game: `jq -r 'select(.kind=="event") | .event.type' game.jsonl`.

## Computer players and the arena

A computer player has a level: `easy` (BasicAi with careless slips) or `normal` (BasicAi).
`ai::createAi()` in `src/ai/levels.cpp` makes the strategy for a level; the strategies
live in `src/ai/strategies`. To see how the levels compare, play them against each other:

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

## Repository layout

```
src/core     rules engine, board/cards/securities data model (no GUI, no network)
src/net      framing, connections, client, LAN discovery
src/ai       computer players: strategy interface, skill levels, the AI driver, features
src/ai/strategies  the strategies themselves (rule-based BasicAi, CarelessAi for Easy)
src/server   GameServer (used in-process by the app and by finans-server)
src/arena    finans-arena: plays computer levels against each other
src/app      QML client: GameController bridge, board layout, QML UI
resources    board/cards/rules data (JSON), marker and building artwork (SVG)
tests        Qt Test unit and integration tests
tools        generators for marker SVGs and Swedish translations
docs         development, architecture, protocol, glossary and rules transcription status
images       photos of the original game (not in git, it is large)
```

See [ARCHITECTURE.md](ARCHITECTURE.md) for how the parts fit together.
