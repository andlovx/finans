# Network protocol (version 2)

TCP, default port **45454**. Each message is a 4-byte big-endian length followed by a
compact UTF-8 JSON object with a `"type"` field. Frames are limited to 4 MiB.

## Discovery

Clients broadcast the UDP datagram `FINANS_DISCOVER_V1` to port **45455**. Servers reply
with JSON: `{name, port, players, maxPlayers, started, version}`.

## Handshake and lobby

| Direction | type | payload |
|-----------|------|---------|
| C→S | `hello` | `{version, name}`. Must come first |
| S→C | `welcome` | `{clientId, host, serverName, game}`. The first client becomes host. `game`: the game's id, the same after a save of it is loaded; a client keeps its seat keys and the fingerprints of saves under it |
| C→S | `join` | `{name, marker, key?}`. Takes a seat for a human player. At the table of a saved game it takes back the empty seat of the player with that name (any case); `marker` is not used. While the game is on, it takes back the seat of a player who left, which the computer plays meanwhile. Either needs the seat's `key` (see `joined`), except for a seat from a save made before keys, and at the table of a saved game on a server that only its own computer reaches |
| S→C | `joined` | `{seat, name, key}`. Reply to `join` only. `key`: the seat's key, for the client to keep; the server and the save keep only its SHA-256 |
| C→S | `addAi` | `{name, marker, level}`. Host only; not at the table of a saved game. `level` is `easy`, `normal` (the default), `hard` or `expert` (the last two when the server has their networks); an unknown level is refused |
| C→S | `start` | `{}`. Host only. A saved game goes on where it was saved; a seat still empty is played by the computer |
| S→C | `lobby` | `{seats:[{name, marker, ai, clientId, level, keyed, abandoned}], started, resumed, game, fingerprint, serverName, maxPlayers}`. `level` only for computer players. `resumed`: the table of a saved game, its seats fixed; `clientId` is -1 for a seat not yet taken. `keyed`: the seat has a key. `abandoned`: a person's seat the computer plays, which its player can take back. `fingerprint`: of the saved game, at its table (else empty) |
| S→C | `seats` | `{players:[playerId…]}`. Sent at game start, and when a seat is taken back: the players this connection controls |
| S→C | `error` | `{message}` |
| C→S | `save` | `{name}`. Host only, while the game is on (not once it is over). Asks for the game, to be saved at the host's computer |
| S→C | `saved` | `{save}`. Reply to `save`: the save file, as `finans-server --save` writes it, with `name` as its name (the players' names when empty) |
| S→C | `fingerprint` | `{game, fingerprint}`. To everyone, whenever a save is made (also `finans-server --save`'s): the hex SHA-256 of the save's `game` object as compact JSON. A client that was at the table of a saved game but never got its fingerprint warns that the save may have been changed |
| C→S | `chat` | `{text, to}`. `to` is a list of player ids; leave it out or empty to send to everyone. At most 500 characters; an empty text is dropped and an unknown player refused with an error |
| S→C | `chat` | `{id, from, fromName, text, to}`. Sent to everyone, or only to the connections of the players in `to` and the sender's own. `from` is the sender's player id, -1 for a spectator. A connection gets each message once; a client with several local players drops the copies with an `id` it has seen. Chat is not written to the game log |

## Game

| Direction | type | payload |
|-----------|------|---------|
| C→S | `command` | `{command, player, args}`. `command` is one of `rollDice`, `buyProperty`, `declineProperty`, `endTurn`, `buyStock`, `build`, `deposit`, `withdraw`, `mortgage`, `redeem`, `sellToBank`, `buyBond`, `placeBid`, `choose`, `bidForPermit`, `auctionCard` and `settleDebt` (see `src/core/command.h` for the args). `choose` with `raise: true` first takes the choice's `plan` when the option costs more than the chooser's cash. `placeBid` and `choose` come from the player the auction or choice is waiting for, who need not be the current player; `mortgage` and `sellToBank` may come from any player at any time (rule b), but `mortgage` only while the player's cash is too little for a debt or for the first choice's costliest option (a house rule, see RULES.md), `bidForPermit` from any player. While anyone is in debt (`debts` in the state) only `mortgage`, `sellToBank` and the debtor's `settleDebt` (take the loans and sales in the debt's `plan`) are accepted |
| S→C | `event` | `{event:{type, …}}`. See below |
| S→C | `state` | `{state:{players, owners, buildings, order, currentIndex, currentPlayer, phase, lastDice, turn, pendingSquare, winner, ...}}`: the whole `GameState` (`src/core/state.cpp`), including the order of play drawn by lot (`order`, player ids; `currentIndex` counts in it), the current player's offers (`purchases`, `builds`, `loans`, `sales`), the other players' loans and sales (`bankDeals`, by player id), the pending `choices` (`[{kind, player, options, data, plan?}]`; `plan` lists the loans and sales that would cover an option the chooser cannot pay for from cash), the face-up `headline`, the entrance `pools`, the `cartel`, the `debts` (`[{player, reason, to, plan:[offer…]}]`: a person who could not pay, whose cash is below zero until loans or sales bring it back; `plan` is the suggestion) and the auction (a bond: `auctionBonds`, the bank's bonds, of which the winner picks one in a `pickBond` choice; or a card a player sells: `auctionCard`, `auctionSeller`) |

The server sends a full `state` after every command it applies. Events always come
before the state they lead to.

### Event types

`gameStarted`, `turnStarted{player, turn}`, `turnSkipped{player, remaining}`,
`diceRolled{player, dice}`, `moved{player, from, to, path, reason}`,
`lapCompleted{player, laps}`, `landed{player, square}`,
`buyOffered{player, square, price}`, `propertyBought{…}`, `propertyDeclined{…}`,
`cannotAfford{…}`, `cashChanged{player, delta, cash, reason}`,
`cashTransferred{from, to, amount, reason}` (`to` = -1 means the bank),
`cardDrawn{player, deck, card, titleSv, titleEn, textSv, textEn}` (clients show the card
`card` from their own data in their language; the Swedish and English texts are for a card
they do not know), `cardSkipped{…}`,
`imprisoned{player, turns}`, `extraThrow{player}`, `permitGranted{player, permit}`,
`stockReceived{player, stock}`, `bondReceived{player, bond}`,
`ruleNotImplemented{player, square, rule}`, `inDebt{player, short, reason, to}`,
`debtSettled{player}`, `bankrupt{player}`, `gameOver{winner}`.
