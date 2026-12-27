# Rules: transcription status

The photos in `images/` hold the full original rule sheet and all components. This file
tracks what has been moved into `resources/` and what the engine implements.

The rule sheet itself is transcribed in [resources/rules/rules_sv.md](../resources/rules/rules_sv.md)
(Swedish, as printed) and translated in [resources/rules/rules_en.md](../resources/rules/rules_en.md).
Players can read it in the game (`F1`, the main menu or the game menu). Rule letters below (a, b, …)
refer to the sheet's "Bestämmelser".

Game data in `resources/data` that has not yet been checked against the photos is marked
`"unverified": true`, or `"placeholder": true` where it is made up for now.

## Components

| Area | Photos | Status |
|------|--------|--------|
| Rule sheet | `images/rules` | **Transcribed** and translated |
| Board, squares 1–60 | `images/board` | Transcribed, and the squares' texts confirmed by the owner of the game. Square 44: holders of 30 % and 40 % shares pay 10 % of those shares' face value. Square 30 (”fortsätt till ruta 1”) sends the piece on forward like the other ”Fortsätt” squares, through the bank (gratuity, the vehicle back) and past 60 to square 1 and its Börstips (decided by the owner of the game) |
| Board geometry | | Approximate (`board_layout.json`) |
| Title deeds ("bevis"), 28 | `images/plots` | **Transcribed** in `deeds.json`: price, building cost, rent with and without the building, loan (= redemption) value, buy-back value, ticket and entrance prices, ticket moves, inheritance tax, permit texts, Koncernen |
| Shares, 16 | `images/stocks` | **Transcribed** in `securities.json`, one entry per certificate (11 kinds) with face value, rate, dividend, buy-back and the squares they belong to. Two buy-back values look odd but are printed so (Sågverket 10 000 kr and AB Affärscentrum) |
| Bonds, 12 (numbered 1–12, rule t) | `images/bonds` | **Transcribed**: no. 1 is the free bond, 2–12 cost 50 kr (7–12 confirmed by the owner of the game, not photographed) |
| Finanstidningen headlines, 12 | `images/finanstidningen` | **Transcribed** in `finanstidningen.json`, texts in `texts/sv.json` and translated; cards that stay face up are marked `staysFaceUp` |
| Börstips, 20 | `images/borstips` | **Transcribed** in `borstips.json`, texts in `texts/sv.json` and translated |
| Bank envelopes, 6 | `images/deposit` | Only printed ”Insatt kapital i banken av spelare nr 1–6”; no rules |
| Banknotes | `images/money` | 10 000, 2 000, 1 000, 500, 200, 50 kr |
| Buildings | `images/houses` | 8 houses, 6 shops, 3 factories |
| Markers | `images/characters` | 6 pieces, plus 2 cars, 2 trains and 1 boat for tickets (rule f) |

## Rules compared with the engine

| Rule | Sheet | Engine today |
|------|-------|--------------|
| Players | 2–6 (7 if the banker does not play) | 2–6 ✔ The bank is always automatic, but the box has 6 pieces and 6 bank envelopes, so 6 is the limit (decided by the owner of the game) |
| Order of play | Drawn by lot | ✔ Drawn by lot at the start (`drawLots` in `rules.json`); the side panel lists the players in that order |
| Start capital | 13 750 kr, one note of each value | ✔ |
| Object | Own all shares (not the free share), or be the last player left | ✔ |
| a) Buying plots, traffic and amusement places, shares | Only on bank squares 44–60 or square 30, before throwing; choose among **all** unowned ones | ✔ (”Buy from the bank”) at the start of the turn, before throwing; not after landing there, except on square 45 (rule i). Site permits A and B lift the place, not the time: they too buy only before throwing, so a permit received on landing is first used the next turn. An extra throw (squares 4 and 48, ”Sportstugan”) is a new ”before throwing”: on 48 anyone may buy before it, on 4 holders of a site permit (decided by the owner of the game). Not during ”Köpstopp” (plots, places and shares; bonds still sell), except for holders of a site permit, each for what it buys: A plots and places, B shares (”Gäller ej spelare som äger Platsbevis A eller B” read with the permits' own texts, decided by the owner of the game); the permit is then used (rule h), on a bank square too |
| a) Building | When passing or stopping on your own plot; costs on the deeds; any plot, no full series needed | ✔ One building per plot, 8 houses, 6 shops and 3 factories in the bank. Only on the plots of the latest throw: after an extra throw (squares 4 and 48, ”Sportstugan”), the plots of the throw before are gone. A flight from the Airport (13) is a jump (”hoppa direkt till ruta 44”): the plots flown over are not passed, so they cannot be built on (decided by the owner of the game). Allowed until you end your turn or throw again (the sheet allows it until the next player throws). Not during ”Byggstopp”, except with site permit A, which is then used (rule h), on plots passed too |
| a) Buying bonds | One bond on square 59, 60 or with ”Stora obligationsdragningen” | ✔ On square 60 in the bank window, until the turn ends. On 59 and with the great draw the player picks a bond by number before the draw (see t) |
| b, c, n) Bank loans and buy-back | Mortgage house and shop plots and houses at any time (deed shows value); no rent while mortgaged; redeem on your turn; bank buys back plots, traffic and amusement places and shares | ✔ with a house rule (see ”House rules” below): mortgage and sell at any time, also during other players\' turns, auctions and choices, but not mortgage a plot bought or a house built in the same turn; redeem before throwing, or on square 45 before going to prison (rule i); sales at the deed prices (any loan is repaid from the price). A mortgaged plot can be built on, and the house then mortgaged too. A building the cash does not pay for can take the suggested loans and sales first, never selling the plot built on |
| m) Deposits | After the first lap; 10 % interest on full withdrawal or on square 60; one lap between deposit and withdrawal | ✔ In the bank (44–60) or at square 30. Interest is 10 % of the whole deposit, rounded down |
| d) Finanstidningen | Applies to all; some headlines stay face up until the next one (”Goda tider”, ”Dåliga tider”) | ✔ All 12 headlines. The face-up one is shown in the side panel and ends when the next card is taken. ”Hausse”: the bank sells every share at double and buys back at double except the 20 % and 50 % shares (decided by the owner of the game). ”Penningvärdet minskar” and ”Inflation” are rounded down to whole kronor. ”Fastighetsskatt”: prisoners pay but stay in prison. ”Alla ett steg”: prisoners do not move, and the drawer must move the three steps, forward or back, not stay (decided by the owner of the game) |
| e) Börstips | Applies to the drawer only | ✔ All 20 tips. ”Fängelsefri” is kept and used automatically, or sold to the highest bidder: every other player bids once, in secret, and the money goes to the seller. ”Anhållen”: bail or prison, the player chooses, and may borrow or sell to the bank for the bail (rule b); the bail comes back with a double on the next throw. ”Gratisobligationen”: the drawer wins 10 000 kr if the free bond is theirs, otherwise pays its owner 5 000 kr; it goes back to the bank either way. ”Tag en Finanstidning”: the headline lying face up is the top card, so it ends; with none open, the top card of the deck goes to the bottom unread (decided by the owner of the game) |
| f) Traffic places | Owner may sell a ticket to the bank; ticket adds steps (deed); Airport jumps to 44; change vehicle by paying the difference; vehicle returns at 44 | ✔ The owner chooses whether to sell (the price goes to the owner); on a bank-owned place the player chooses whether to buy; the owner rides free. Taxi +2, train +3, boat +1 or −1 (the player chooses after throwing); Airport flies straight to 44. Change vehicle by paying the difference. 2 cars, 2 trains, 1 boat; the vehicle goes back on reaching the bank, its steps still counting for the throw that gets there (decided by the owner of the game). No tickets in ”Dåliga tider”. ”Goda tider”: car and train passengers choose 1–10 steps instead of throwing |
| g) Amusement places | Every non-owner pays entrance when someone stops there; money piles up until the owner lands there | ✔ Also when the owner stops there (”då någon stannar”): the others pay, and the owner then takes the pile with their entrance in it. The pool is shown on a tag beside the square, on the side away from its number strip. The owner takes it on landing, when the bank buys the place back, or with the Börstips card. Entrance is still paid in ”Dåliga tider” (its ”tickets” are read as the traffic places’) |
| h) Site permits A and B | To the first player to stop there; effect on the deeds | ✔ A: buy plots or places anywhere before throwing, or put up buildings anywhere until the turn ends; B: buy shares anywhere before throwing (the deeds' ”när Ni vill” read as lifting rule a's place, not its time). The deeds say ”tomter” and ”aktier”: used once means on one turn, buying as many as the player likes; when that turn ends the permit goes back to the bank, free for the next player to stop there. A permit may be sold to another player: any player may bid for it, and its owner sells or refuses |
| i) Prison | Square 45: do business first, then 2 throws in prison; income from players but not the bank | ✔ On 45 the player does all business with the bank (buy, deposit and withdraw, mortgage, redeem, sell), then goes to prison (square 2) on ending the turn. In prison no gratuity, interest, bank dividends or bond prizes (a winning bond is then kept) |
| j) Inherited plot | Free to the first player to stop there; build on your turn; owner pays inheritance tax on landing (deed) | ✔ Others pay rent from the deed. The house can only be built before throwing. The bank buys it back like other plots, after which it is free again |
| k) Sports cabin | Bought by the first player to land on 39 | ✔ Bought on landing. The owner landing there may go on to 51, without a gratuity |
| o) Gratuity | Entering the bank (square 44): extra throw, 1 000 kr per pip; ”Goda tider” +5 000 kr; ”Dåliga tider” lowest die only | ✔ On any move from below 44 to 44 or beyond, including both headline variants. Not in prison |
| p) Square 60 | Bond, interest and dividends; with ”Goda tider” for all players; auction if bonds run out | ✔ Interest, bank dividends (as on square 33) and one bond. With ”Goda tider” every player gets interest and dividends and may buy a bond, picked by number; with fewer bonds than players, the ones left are auctioned one by one |
| r) Trading | No sales between players | ✔ (no trading) |
| s) Shareholder discount | 10 % off rent per share in that property (built plots only) | ✔ Shares count for the squares printed on them (Koncernen for 41–43) |
| t) Bond draws | Small draw on 59, great draw by headline; prize by dice (sum, highest, lowest); winning bonds return to the bank | ✔ Small draw pays 10 000, 5 000 and 3 000 kr; the great draw's prizes come from the card. With equal dice the third prize goes to the number below (two 1s: number 12), as printed. The rule does not say when the player buys the bond; here it is bought first, so that it can win in the same draw. The draw is shown with the dice and the winners |
| u) Bankruptcy | Bank buys up the property; creditor gets the cash | ✔ A debt is first covered from the deposit, but only where it may be withdrawn (rule b): in the bank (44–60) or at square 30, on the player's own turn, a lap after it was made; all of it taken out brings the interest (rule m). Elsewhere the deposit stays, and goes to the creditor only if the player goes bankrupt. Then a person is shown the mortgages and sales to the bank that cover it, smallest first, mortgages before sales, and either accepts them or takes loans and sells as they choose; the game waits meanwhile, their cash below zero. Computer players take the suggestion at once (decided by the owner of the game; rule b allows these at any time). Only when loans and sales cannot cover the debt is the player bankrupt |
| v) The group (Koncernen, 41–43) | Needs the 100 000 kr share and an industrial plot; forces sale of 41–43 to the bank | ✔ Bought like a plot for 50 000 kr in all (decided by the owner of the game). All owners of 41–43, the buyer too, sell them to the bank first. Then rent, factories (125 000 kr) and buy-back come from the Koncernen deed, per plot. The compulsory sale and the purchase happen at once, so the buyer cannot wait any throws |
| Square 46: bond auction | The bank sells one bond to the highest bidder | ✔ Every player bids once, in secret, at least 50 kr (the face value); ties go to the first bidder from the player on 46. The rule does not say which bond is sold; here the winner picks it by number among those the bank has, as at the bank window. With no bonds left nothing happens |
| x) Passing 60 | Stop on square 1 whatever the dice say, take a Börstips | ✔ (`stopAtStart`; first-lap rule from the board). Not for a card that names the square to go to: ”Fortsätt till ruta 26” and ”Sportstugan” drawn on square 40 go round to their square, passing square 1 without a Börstips (the lap still counts). The Börstips is only for coming round: a player sent back to square 1 from square 11 takes none (decided by the owner of the game; the text on square 1 repeats rule x) |
| Cartel (optional addition) | Players may form a cartel against a dominant player | ✔ See ”The cartel” below. Can be switched off with `"cartel": false` in `rules.json` |
| Rent | From the deeds, with and without buildings | ✔ House, shop and industrial plots, the inherited plot and Koncernen. Traffic and amusement places sell tickets and charge entrance instead |

Squares 55 and 56 hand out the free share and the free bond, which exist once each; nothing
happens while another player holds them.

Card effects are written as data in the card files (`effect.type`), and the engine runs all of
them. Where a player must decide (a ticket, which way to move, bail, ...) the engine waits for a
choice (`Phase::AwaitChoice`), which may belong to a player other than the one whose turn it is.

A lap is counted when a forward move reaches or passes square 1; moving back onto square 1 (square
11) does not count.

## House rules

Where the rule sheet leaves a hole, the game plays by a house rule instead of the printed text.

- **Nothing bought is mortgaged in the same turn** (rule b, decided 2026-12-23). The sheet
  allows loans at any time, and so does the game: in or out of turn, to pay, to buy, to build or
  to bid. But every house and shop plot can be mortgaged for exactly its price, and a house for
  exactly what it cost to build. A player on a bank square could then buy a plot, mortgage it,
  buy the next with the money, and so on, taking every free plot for almost nothing. So a plot
  bought from the bank cannot be mortgaged in the turn it was bought, and a house not in the
  turn it was built (the plot under it can be, if it was bought earlier). From the next turn on
  they can. A plot already owned can always pay for another. Redeeming a mortgage is unchanged:
  before throwing, on your own turn.
- **A purchase from the bank can be undone until the throw** (decided 2026-12-27). The sheet
  says nothing about changing one's mind; at a real bank window a wrong card would simply be
  handed back. So a plot, place, share or bond bought from the bank can be given back for
  exactly what it cost, in any order, until the player throws (or, on square 45, ends the turn),
  as long as nothing was done with it: not built on, mortgaged or sold, and nobody else has been
  asked anything since (a choice, an auction or a bid). A site permit used only for what was
  given back is unused again (rule h), unless something was built this turn; the one bond of
  rule a may be bought again. Koncernen, the Sports cabin and tickets are not bank purchases
  and cannot be undone.

## The cartel

The sheet leaves several points open; the engine reads them like this:

- A cartel is offered once per player, as soon as that player owns the 100 000 kr share or all of
  the industrial plots 41–43. Every other player who is not bankrupt or in prison is asked; it is
  formed when at least two join. Only one cartel exists per game.
- The director is chosen by lot. Each other member pays up to 1 000 kr (`cartelSalary`) into the
  director's salary and hands over cash, shares and bonds. All members then move to square 1.
- Members share one purse, held by the director: rents, dividends and prizes go into it and every
  payment comes out of it. Payments between members cost nothing.
- Only the director does business: buying, building, loans and sales, on all members' plots. The
  others may not use the bank or bid at the auction on square 46. Nobody in the cartel may deposit
  or withdraw; deposits made before stay with their owner, but interest on them goes to the cartel.
- The cartel's shares do not count towards winning by owning all shares.
- After the director's second lap (`cartelLaps`) the cartel is dissolved: shares are sold at the
  bank's buy-back price (”Hausse” included) and bonds at face value. Plots and places bought during
  the cartel are sold at their buy-back price (house plots, which have none, at their loan value),
  minus any loan, and buildings put up during the cartel on members' own plots likewise. The total
  is shared equally between the members; what cannot be split evenly (a few kronor) stays with
  the bank. The director also keeps the salary. Everyone moves to square 1.
- If the cartel cannot pay a debt, every member goes bankrupt.

Board squares not covered by the sheet keep their printed text (`texts/sv.json`). Square 44
("Kontant inbetalning …") is also where the bank starts, so its effect and the gratuity both apply.
