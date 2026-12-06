# Finans

A digital version of **Finans**, a classic Swedish board game: walk the board, buy
plots and enterprises, collect rent, and trade in shares (*aktier*) and bonds
(*obligationer*). Written in C++/Qt 6 with a QML front end. Runs on Linux, Windows
and macOS.

Ways to play:

- **Local game.** Several people share one computer (hot seat) and can add computer players.
  A game server runs inside the app.
- **LAN game.** One player hosts from the app, or you run the headless
  `finans-server`. Others join from their own computers, and the server can be found automatically on the local network.
- **Computer players.** These use pluggable AI strategies that run on the server.

![The cover of the original Finans board game box](docs/images/cover.jpg)

## Building and development

See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) for requirements, build steps, tests,
packaging, development aids and the repository layout.

## Board views

| Mode | Key | What it does |
|------|-----|--------------|
| Overview | `1` | The whole board, fitted to the window |
| Follow | `2` | Zoomed in on the active player's marker, following it as it moves |
| Director | `3` | Automatic camera (default). Shows the overview between turns, follows a marker while it walks, then eases back out |
| Free | `4` | Drag to pan, scroll or pinch to zoom, double-click a square to zoom in on it. A minimap shows where you are |
| Tilt | `T` | Leans the board back, like sitting at the table. Combines with any mode |

`Space` rolls the dice when it is your turn. Click a square to see its details, or a player in
the side panel to see everything they own.
`F11` switches full screen on and off; to start in full screen, run `finans --fullscreen`.
`F1` shows the rules of the original game, in Swedish or English (also in the main menu and the game menu).

## Third-party assets

The board print uses IBM Plex Sans Condensed (Bold and SemiBold), © IBM Corp., under the SIL Open
Font License 1.1; see `resources/fonts/OFL.txt`.
