# Finans

<img src="resources/icon/finans.png" alt="The Finans icon: the board's bank seen from above" width="128" align="right">

A digital version of **Finans**, a classic Swedish board game: walk the board, buy
plots and enterprises, collect rent, and trade in shares (*aktier*) and bonds
(*obligationer*). Written in C++/Qt 6 with a QML front end. Runs on Linux, Windows
and macOS.

Ways to play:

- **Local game.** Several people share one computer (hot seat) and can add computer players.
  A game server runs inside the app.
- **LAN game.** One player hosts from the app, or you run the headless
  `finans-server`. Others join from their own computers, and the server can be found automatically on the local network.
  The host adds computer players and starts the game: on `finans-server`, a player on the
  server's own computer, or else the first to connect.
- **Computer players.** These use pluggable AI strategies that run on the server.
- **Saved games.** Save the game from the game menu (Ctrl+S) and continue it another day
  from *Saved games* on the start window: at this computer, or hosted on the LAN, where
  the other players join again under their own names. On `finans-server` the host saves
  it at their computer the same way. `finans-server --save <file>` also saves
  its game every turn, and `--load <file>` continues it after a restart.
- **Seats kept for their players.** In a game on the LAN, only a player's own computer can
  take their seat in a saved game, or take it back from the computer after leaving.
  When a saved game is loaded, the lobby warns a player if the save was not one made
  while they were at the table, since it may have been changed.
- **Provably fair dice.** In a game hosted elsewhere, the dice and the cards come from a seed
  that every player's computer helps draw, so the host cannot choose them. When the game
  is over, each computer plays it through again and says whether every throw, card and
  rule was what it should have been.

![The flat board, with the side panel showing whose turn it is, the dice, the latest Finanstidningen card and the players](docs/images/board-2d.png)

*The flat board, with the side panel.*

![The 3D board leaned back, with the pieces and buildings standing on it and the narrow side panel](docs/images/board-3d.png)

*The 3D board, tilted, with the narrow side panel.*

![The game on an Android phone held sideways, with the board filling the screen beside the narrow side panel](docs/images/phone.png)

*On an Android phone.*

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
| Fill | `5` | The whole board, stretched to fill the window |
| Driver's seat | `6` | On the 3D board: sit in the vehicle whose turn it is and look out of its front. It drives evenly from square to square, without hopping. A strip at the top shows the square you are on and the next ones, with their owners' colours; while the vehicle walks it counts down the steps, the squares still to pass are outlined on the board and the one it stops on glows. The squares are raised like a road above the rest of the board, with a kerb down to it. Round the board is the room it lies in: the table, as large as the board, and its chairs, the floor far below, a window with an evening town, a bookcase, a sideboard with a radio under a pop-art print of dice, a sofa, pictures and the lamp over the table. Beside the track a signpost at every square shows its number and name, and an owned square flies its owner's pennant (hanging down when mortgaged), and the other players' names float over their pieces. A card below the strip tells about the square it stops on, and a mini-map shows where you are, with your vehicle as an arrow. Drag to look round |
| Driver's cab | `C` | In the driver's seat, show the inside of the vehicle round the view: windscreen, bonnet and steering wheel; cab windows, boiler and firebox; bow, wheel and compass; or canopy, nose and stick. Looking round, the vehicle's sides and back are round you: doors and back seat, cab walls and tender, wheelhouse walls and door, or cockpit and wing. The wheels turn with the track, the dials rise while driving and the plane banks in turns |
| Room round the board | `I` | In the driver's seat, show the room the board lies in: its table and chairs, the floor, the walls with their window, furniture and pictures, and the lamp. Off, the board lies in the dark |
| Tilt | `T` | Leans the board back, like sitting at the table. Combines with any mode |
| Turn board | `Q` / `E` | Turns the board a quarter turn left or right, to see it from another side. On the 3D board it turns freely about every axis: drag with the right mouse button (or `Ctrl` and the left) sideways to turn it round, up and down to lean it back from straight above to nearly edge on, and with `Shift` sideways to roll it. Two fingers twisted turn it too |
| Turn back | `R` | Turns the board back to how it is printed, GO at the bottom right, not rolled and leaning back as far as at first |
| 3D board | `B` | The board, pieces and buildings in 3D, seen by one camera (default). Turned off, or without 3D graphics, a flat board with pictures of the pieces |
| Glossy pieces | `G` | Polished pieces with crisp highlights, reflecting a room around them (3D board) |

`Space` rolls the dice when it is your turn. Click a square to see its details, a player in
the side panel to see everything they own, or a card pile to browse all its cards.
`F11` switches full screen on and off; to start in full screen, run `finans --fullscreen`.
`H` (or *Help → Controls* in the game menu) lists the keys, views and settings and what they do.
`F1` shows the rules of the original game, in the language you play in (also in the main menu and the game menu).
The magnifying glass (or `Ctrl+F`) opens a search that finds a word as you type; `Enter` or `F3` goes to the next match, with `Shift` to the one before.

## License

Finans is free software: you can redistribute it and/or modify it under the terms of the
GNU General Public License as published by the Free Software Foundation, either version 3
of the License, or (at your option) any later version. See [LICENSE](LICENSE).

That covers the source code and the project's own artwork: the drawings in
`resources/pictures`, `resources/markers` and `resources/buildings`, and the board as
drawn by the app. The following are not covered:

- **Font.** The board print uses IBM Plex Sans Condensed (Bold and SemiBold), © IBM Corp.,
  under the SIL Open Font License 1.1; see `resources/fonts/OFL.txt`.
- **Material from the original game.** The rule sheet in `resources/rules` (the Swedish
  text and its translations), the card and board texts in
  `resources/data/texts/sv.json` (with their translations in the other files there), and the
  photo of the box cover in `docs/images/cover.jpg` reproduce the original 1950s
  *Finans* game. They belong to its rights holders and are included only so the game
  can be played as it was printed.
