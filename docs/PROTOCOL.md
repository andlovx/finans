# Network protocol (version 4)

TCP, default port **45454**. Each message is a 4-byte big-endian length followed by a
compact UTF-8 JSON object with a `"type"` field. Frames are limited to 4 MiB.

## Discovery

Clients broadcast the UDP datagram `FINANS_DISCOVER_V1` to port **45455**. Servers reply
with JSON: `{name, port, players, maxPlayers, started, version, markers}`. `markers`: the
pieces the seats have, which the join page greys out (a player who joins with one gets
another, see `join`).

## Handshake and lobby

| Direction | type | payload |
|-----------|------|---------|
| C→S | `hello` | `{version, name}`. Must come first |
| S→C | `welcome` | `{clientId, host, serverName, game, seedCommit}`. The first client becomes host; but one connecting from the server's own computer takes over from a host elsewhere, who then gets a `welcome` with `host: false` (the new host's after a host leaves has `host: true`). `seedCommit`: see Fair play. `game`: the game's id, the same after a save of it is loaded; a client keeps its seat keys and the fingerprints of saves under it |
| C→S | `join` | `{name, marker, key?, commit}`. Takes a seat for a human player, with the first free piece of the box if another seat has `marker`. `commit`: see Fair play. At the table of a saved game it takes back the empty seat of the player with that name (any case); `marker` is not used. While the game is on, it takes back the seat of a player who left, which the computer plays meanwhile. Either needs the seat's `key` (see `joined`), except for a seat from a save made before keys, and at the table of a saved game on a server that only its own computer reaches |
| S→C | `joined` | `{seat, name, key}`. Reply to `join` only. `key`: the seat's key, for the client to keep; the server and the save keep only its SHA-256 |
| C→S | `addAi` | `{name, marker, level}`. Host only; like `join`, the first free piece if `marker` is taken; not at the table of a saved game. `level` is `easy`, `normal` (the default), `hard` or `expert` (the last two when the server has their networks); an unknown level is refused |
| C→S | `marker` | `{seat, marker}`. Before the game starts, not at the table of a saved game: the seat takes the piece `marker`, which no other seat may have. A person's seat only from its own connection, a computer's only from the host |
| C→S | `start` | `{}`. Host only. A saved game goes on where it was saved; a seat still empty is played by the computer |
| S→C | `lobby` | `{seats:[{name, marker, ai, clientId, level, keyed, abandoned}], started, resumed, game, fingerprint, seedCommit, serverName, maxPlayers}`. `level` only for computer players. `resumed`: the table of a saved game, its seats fixed; `clientId` is -1 for a seat not yet taken. `keyed`: the seat has a key. `abandoned`: a person's seat the computer plays, which its player can take back. `fingerprint`: of the saved game, at its table (else empty) |
| S→C | `seats` | `{players:[playerId…]}`. Sent at game start, and when a seat is taken back: the players this connection controls |
| S→C | `error` | `{message}` |
| C→S | `save` | `{name}`. Host only, while the game is on (not once it is over). Asks for the game, to be saved at the host's computer |
| S→C | `saved` | `{save}`. Reply to `save`: the save file, as `finans-server --save` writes it, with `name` as its name (the players' names when empty) |
| S→C | `fingerprint` | `{game, fingerprint}`. To everyone, whenever a save is made (also `finans-server --save`'s): the hex SHA-256 of the save's `game` object as compact JSON. A client that was at the table of a saved game but never got its fingerprint warns that the save may have been changed |
| C→S | `chat` | `{text, to}`. `to` is a list of player ids; leave it out or empty to send to everyone. At most 500 characters; an empty text is dropped and an unknown player refused with an error |
| S→C | `chat` | `{id, from, fromName, text, to}`. Sent to everyone, or only to the connections of the players in `to` and the sender's own. `from` is the sender's player id, -1 for a spectator. A connection gets each message once; a client with several local players drops the copies with an `id` it has seen. Chat is not written to the game log |

## Fair play

The dice and the cards come from a seed that neither the host nor any one player can
choose, and when the game is over every player's computer checks the whole game
(`core/fairplay.h`).

| Direction | type | payload |
|-----------|------|---------|
| S→C | (in `welcome` and `lobby`) | `seedCommit`: the hex SHA-256 of the server's secret, 32 random bytes it keeps until the game is over. Empty when the server has a fixed seed (`finans-server --seed`): then there is no fair play |
| C→S | (in `join`) | `commit`: the hex SHA-256 of the client's contribution, 32 random bytes of its own |
| S→C | `seedRequest` | `{}`. When the host starts the game, to each connection with a seat: the game starts when all have answered (or left). No one may join meanwhile |
| C→S | `seed` | `{value}`. The contribution, in hex; refused unless it has the hash committed to |
| S→C | `seedsUsed` | `{commitment, contributions}`. Just before the game starts (or goes on from a save): the server's `seedCommit` and every contribution, in hex, in the order of the seats. The engine's seed is the SHA-256 of the secret followed by the contributions (`GameEngine::reseed()`). A client records every `event` and the last `state` from here |
| S→C | `audit` | `{secret, contributions, start, settles, steps}`. When the game is over. `secret` in hex. `start`: `{rules, players:[{name, marker, ai}]}` for a new game, `{game}` (the save's) for one that went on from a save. `settles`: per seat, whether its player settles their own debts. `steps`: every command the engine was given, `{command}`, and every change of hands, `{settles:{player, on}}`, in order |
| S→C | `auditSteps` | `{steps}`. Only when the audit would be larger than a frame (4 MiB): the first steps go ahead in as many of these as needed, each smaller than a frame, and `audit` has the rest. A client puts them in front of the audit's steps |

A client checks that the secret has the hash it was shown before it gave its
contribution, that its contribution is among those used, and, for a saved game, that
`start.game` has the fingerprint the lobby showed. Then it plays the game through
again: the engine from `start`, reseeded, `settles`, the start (for a new game) and
the steps. Every event and the last state must be the ones it recorded. This shows
dice, shuffles or rules that were not what the seeds and the commands give. Play
before the start (or the resumption) is not covered: the part of a game before it was
saved is checked only if it is played to its end.

## Game

| Direction | type | payload |
|-----------|------|---------|
| C→S | `command` | `{command, player, args}`. `command` is one of `rollDice`, `buyProperty`, `declineProperty`, `endTurn`, `buyStock`, `build`, `deposit`, `withdraw`, `mortgage`, `redeem`, `sellToBank`, `buyBond`, `placeBid`, `choose`, `bidForPermit`, `auctionCard`, `settleDebt` and `undoPurchase` (see `src/core/command.h` for the args). `choose` with `raise: true` first takes the choice's `plan` when the option costs more than the chooser's cash. `build` with `raise: true` likewise first takes the square's plan in `buildPlans` when the building costs more than the cash. `placeBid` and `choose` come from the player the auction or choice is waiting for, who need not be the current player; `mortgage` and `sellToBank` may come from any player at any time (rule b), but `mortgage` not for a plot bought or a house built in the same turn (a house rule, see RULES.md), `bidForPermit` from any player. `undoPurchase` (args `square`, `stock` or `bond`) from the current player, for one of their purchases in `undoable` (a house rule, see RULES.md). While anyone is in debt (`debts` in the state) only `mortgage`, `sellToBank` and the debtor's `settleDebt` (take the loans and sales in the debt's `plan`) are accepted |
| C→S | `busy` | `{busy}`. The client's screen still shows what happened (a dialog to close, the dice, a walk), or the game is paused while a menu dialog is open, or no longer. While any client is busy the computer players wait; they go on a thinking delay after the last is done |
| S→C | `event` | `{event:{type, …}}`. See below |
| S→C | `state` | `{state:{players, owners, buildings, order, currentIndex, currentPlayer, phase, lastDice, turn, pendingSquare, winner, ...}}`: the whole `GameState` (`src/core/state.cpp`), including the order of play drawn by lot (`order`, player ids; `currentIndex` counts in it), the current player's offers (`purchases`, `builds`, `loans`, `sales`) and the bank purchases they may still undo (`undoable`: `[{kind, square?, id?, price, permit?, startedPermit?, cartelPlot?}]`, `kind` plot, stock or bond) and, by square, the loans and sales that would pay for a building the cash does not (`buildPlans`; never selling that plot), the other players' loans and sales (`bankDeals`, by player id), the pending `choices` (`[{kind, player, options, data, plan?}]`; `plan` lists the loans and sales that would cover an option the chooser cannot pay for from cash), the face-up `headline`, the entrance `pools`, the `cartel`, the `debts` (`[{player, reason, to, plan:[offer…]}]`: a person who could not pay, whose cash is below zero until loans or sales bring it back; `plan` is the suggestion) and the auction (a bond: `auctionBonds`, the bank's bonds, of which the winner picks one in a `pickBond` choice; or a card a player sells: `auctionCard`, `auctionSeller`) |

The server sends a full `state` after every command it applies. Events always come
before the state they lead to.

### Event types

`gameStarted`, `turnStarted{player, turn}`, `turnSkipped{player, remaining}`,
`diceRolled{player, dice}`, `moved{player, from, to, path, reason}`,
`lapCompleted{player, laps}`, `landed{player, square}`,
`buyOffered{player, square, price}`, `propertyBought{…}`, `propertyDeclined{…}`,
`purchaseUndone{player, kind, square?, stock?, bond?, price}`,
`cannotAfford{…}`, `cashChanged{player, delta, cash, reason, square?, deck?}`,
`cashTransferred{from, to, amount, reason, square?, deck?, forced?}` (`to` = -1 means the bank; `forced`: a ticket the owner chose to sell, which the player on the square had to buy;
`square` is the square the payment is for, such as the plot of a rent or square 50 for a
bill, and `deck` the deck of the card behind it, so that clients can tell why it is made),
`cardDrawn{player, deck, card, titleSv, titleEn, textSv, textEn}` (clients show the card
`card` from their own data in their language; the Swedish and English texts are for a card
they do not know), `cardSkipped{…}`,
`imprisoned{player, turns}`, `extraThrow{player}`, `permitGranted{player, permit}`,
`stockReceived{player, stock}`, `bondReceived{player, bond}`,
`ruleNotImplemented{player, square, rule}`, `inDebt{player, short, reason, to}`,
`debtSettled{player}`, `bankrupt{player}`, `gameOver{winner}`.
