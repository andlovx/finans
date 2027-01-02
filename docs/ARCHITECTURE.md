# Architecture

```
            ┌──────────────── finans (QML app) ────────────────┐
            │  QML UI  ⇄  GameController                       │
            │               │  one GameClient per local player │
            │               ▼                                  │
            │   ┌── in-process GameServer (local / host) ──┐   │
 remote  ───┼──►│  TCP + JSON frames   GameEngine  AiDirector│  │
 clients    │   └──────────────────────────────────────────┘   │
            └──────────────────────────────────────────────────┘
                        or: finans-server (headless, same GameServer)
```

## Principles

- **The server is authoritative.** Only `GameEngine` (in `src/core`) changes the game
  state. Clients send *commands* (roll, buy, decline, end turn). The server replies with
  *events* and *state snapshots*.
- **Each player has their own connection.** Every human player owns a `GameClient`
  connection, including in a hot-seat game where they share one machine. The server checks
  that a command comes from the connection that controls that player. Hot seat, LAN and
  mixed games therefore follow exactly the same rules.
- **Local games are network games too.** A local game starts a `GameServer` inside the
  app on `127.0.0.1` with a random port. A LAN host listens on all interfaces and
  answers UDP discovery probes.
- **Rules and data are kept apart.** The board, the cards, the securities and the rule
  parameters are JSON files in `resources/data`, compiled into `finans_core`. Rendering
  geometry (`board_layout.json`) belongs to the app only.
- **AI runs on the server.** `AiStrategy::decide(state, board, self)` is a pure function
  of the visible state; strategies that look ahead override `decide(engine, self)` and
  try commands on a copy of the engine made for their seat. That makes strategies easy
  to test and to train offline by self-play against `GameEngine` with no UI or network. `AiDirector` calls them after a
  short delay, scaled by the number of squares just walked, so clients can finish
  animating. If a human disconnects mid-game, an AI takes over their seat.

## Engine flow

```
AwaitRoll ──roll──► move along path ──► resolve landing square
                                         ├─ unowned property → AwaitBuyDecision ─buy/decline─┐
                                         ├─ extra throw      → AwaitRoll                     │
                                         └─ otherwise        → AwaitEndTurn ◄────────────────┘
AwaitEndTurn ──endTurn──► next player (skipping prisoners and bankrupt players)
```

Moving onto a square can chain further: "continue to square 18", a card that moves
you, going to prison. `Rules::maxMoveChain` stops an endless chain. Each step emits a
`moved` event with the full path, which the client animates square by square.

`Rules::stopAtStart` reflects "Stanna på ruta 1": a lap always ends on square 1,
where the player takes a Börstips card.

## Client

- `GameController` (a QML singleton) turns network messages into QML properties
  (`players`, `owners`, `phase`, ...) and signals (`playerMoved`, `diceRolled`,
  `cardDrawn`). Only the primary connection feeds the UI. The other local connections
  are used only to send commands for their own players.
- What the server sends waits its turn in `GameController`'s inbox. An event or state is
  taken up only while `BoardView`'s timeline is idle (`setBoardBusy`), so what a landing
  does follows the dice and the walk. A state first has its notices told, and comes
  into view (money, ownership, a bankruptcy, the log lines of its events) once they are
  closed. Until then the client reports itself `busy` (PROTOCOL.md). The game menu's
  dialogs (save, leave, quit) pause it the same way while they are open (`setPaused`).
- `BoardLayout` expands `board_layout.json` (rows, explicit rectangles, arc segments)
  into polygons, label boxes and marker anchor points.
  In "Fill window" the board is stretched sideways; `GameController.boardStretch` then has it lay
  out 18-26 shallower by as much, so that every straight run looks equally deep.
- The QML is in `src/app/qml`, one folder per purpose: `pages/` (main menu, new game,
  lobby, the game screen), `board/` (the board and its camera, squares, playing pieces and buildings;
  `board/faces/` has one file per kind of square face, `board/art/` the drawings),
  `panel/` (the side panel), `popups/` and `controls/` (small reusable controls). All
  of it is one module, `Finans`, so types are used by name whatever their folder.
- There are two windows. `pages/MenuWindow.qml`, the start window, holds the menu card and
  the start pages (new game, join, lobby) in a stack, each page sliding in over the one
  before. It has no frame and a see-through background, so only the cards show, with a
  shadow (`controls/CardShadow.qml`); a card's empty parts are dragged to move it. Its
  rules open in a window of their own (`popups/RulesWindow.qml`), as it is too small for
  the rules popup. The version in the menu card's corner, and About in the game menu, open `popups/AboutPopup.qml`,
  with the licence and the versions of Qt, the system, the network protocol and the save
  files, which Copy puts on the clipboard in English for bug reports. `Main.qml`, the game window, holds the game screen, and only one of the
  two windows shows: the game window while there is a game (`GameController.inGame`), the
  start window otherwise. `controls/FinansWindow.qml` gives every window the same dark
  controls. The start window does without the multisampling of the 3D format
  (`main.cpp`): with it, some drivers draw nothing of a see-through window.
- `board/BoardView.qml` holds what both boards share: the camera (see the README for the
  view modes), the pieces' walks (`PieceWalker`, one per player, which draws nothing),
  where pieces and buildings stand, the mouse, the minimap and the popups. The board is
  1000×1000 units and the camera is a centre point plus a zoom level.
- One of two boards draws it. `Board2D.qml` is the flat board: items, leaned back by a
  perspective `Rotation` when tilted, its pieces (`Piece2D`) and buildings (`Building2D`)
  pictures of the 3D models (`MarkerStudio.qml` renders them); it is the fallback for the
  software renderer, or when the 3D board is turned off. `Board3D.qml`, the default, is one
  3D scene seen by one camera, the printed board a texture on the table and the pieces and
  buildings models (`Piece3D`, `pieces/`) standing on it. Both draw the same printed board
  (`BoardSurface`), and offer `BoardView` the same few things: `boardPointAt()`, the surface for the minimap and
  the square signals. The view is rendered as a layer so the tilt can't interfere with
  the rest of the scene.
- Marker positions are driven by `moved` events, not by snapshots, so each step can be
  animated. Snapshots only place a marker directly when it is idle, for example after
  joining a game in progress.

## Saved games

- `GameEngine::saveJson()` holds everything the engine needs to go on: the rules, the
  `GameState`, the order of both decks (and the cards held) and the sealed bids.
  `GameEngine::restore()` builds the engine of a saved game from it, with dice of its own.
  A save of other cards (another version of the game) is refused.
- `GameServer::saveGame()` adds the seats, with the computer players' levels.
  `GameServer::loadGame()` sets the table of a saved game: the computer players are
  seated, and each other player takes their seat again by joining under the same name.
  When the host starts, the game goes on where it was saved, and a seat still empty is
  played by the computer, as when a player leaves.
- The save file is the same for the app and `finans-server`: `GameServer::saveFile()`
  wraps the game with a summary for the list (the name, when, the turn and the players),
  and `GameServer::loadFile()` takes it back. `GameServer::setAutosave()`, used by
  `finans-server --save`, writes it whenever a new turn begins. The host of a game on
  another server gets it with the `save` message, to save at their own computer.
- `GameController` keeps the app's saves in `saves/` in its data folder, and marks the
  players who were at this computer. Played on at this computer, all the people play here; hosted on
  the LAN, those who were here sit here again and the others join over the network.
  A game saved from another server is continued hosted on the LAN.
- Seat keys keep a seat for its player. A person who joins gets a random key for their
  seat (`joined`); the server and the save keep only its SHA-256. Taking the seat of a
  saved game needs the key, and so does taking back, while the game is on, the seat of
  a player who left and whom the computer plays meanwhile. A server on this computer
  only (`GameServer::setSeatKeysRequired(false)`, a game not hosted on the LAN) does
  without them; a save from before keys is taken by name.
- A save's fingerprint (`GameServer::fingerprint()`, the SHA-256 of its `game`) is sent
  to everyone at the table whenever a save is made, and the lobby of a saved game shows
  it. The app keeps its keys and the fingerprints it got by game id
  (`GameServer::gameId()`, kept in the save) in `games.json` in its data folder
  (`GameRecords`). In the lobby of a game it was at, a save it never got the fingerprint
  of is reported as possibly changed. This shows a save edited by hand; it cannot stop
  a host who runs a changed program.

## Fair play

- The engine's dice and shuffles come from one generator. `GameEngine::reseed()` seeds
  it with 256 bits instead of the constructor's 32, too many to find by trying seeds
  against the throws seen.
- The server commits to a secret (its hash in `welcome` and `lobby`) and every
  person's computer to a contribution (its hash in `join`). At the start they show
  their contributions, and the seed is the hash of the secret and all of them
  (`fairplay::seed()`): neither the host nor any one player can choose the dice.
- The server keeps what it takes to play the game through again: how it started, who
  settles their own debts, and every command and change of hands. When the game is
  over it sends that with its secret (`audit`). `GameClient` records the events and the
  last state from the start, and `GameController` checks the game with
  `fairplay::verify()` when it is hosted elsewhere; the game-over box shows the result
  as a shield in its top right corner (`controls/FairPlayBadge.qml`), green with a tick
  or red with an exclamation mark, which opens `popups/FairPlayPopup.qml` with the
  result in words.
- A check that fails is written down to find out why (`fairplay::report()`): the
  verdict, the first event that differs as seen and as played through again (or the two
  states), the audit, everything the computer recorded, and its version, system and CPU.
  The file is `fairplay/fairplay-<date>-<time>.json` in the app's data folder
  (`~/.local/share/Finans/Finans` on Linux, `~/Library/Application Support/Finans/Finans`
  on macOS, `%APPDATA%\Finans\Finans` on Windows); the Events tab names it, and the
  differing event also goes to the app's log output. For a failed check the shield's
  popup also lists the fields that differ, as seen and as played through again, with
  buttons to copy the details and to show the file.
- A fixed seed (`GameServer::setSeed()`, `finans-server --seed`) turns it off, so that
  the same seed still gives the same game.

## Extending the rules

1. Add the data to `resources/data/*.json` (a new square type also needs an entry in `core/types.*`).
2. Handle it in `GameEngine::resolveLanding` / `applyCardEffect`, and emit an event.
3. Describe the event in `GameController::describeEvent`, and add any animation in QML.
4. Add a test in `tests/tst_engine.cpp`.
