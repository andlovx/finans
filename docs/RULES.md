# Rules: transcription status

The photos in `images/` hold the full original rule sheet and all components. This file
tracks what has been moved into `resources/` and what the engine implements.

The rule sheet itself is transcribed in [resources/rules/rules_sv.md](../resources/rules/rules_sv.md)
(Swedish, as printed) and translated in [resources/rules/rules_en.md](../resources/rules/rules_en.md).
Players can read it in the game (`F1`, the main menu or the game menu). Rule letters below (a, b, …)
refer to the sheet's "Bestämmelser".

## Components

| Area | Photos | Status |
|------|--------|--------|
| Rule sheet | `images/rules` | **Transcribed** and translated |
| Board, squares 1–60 | `images/board` | Transcribed. Squares 6, 33, 44 and 52 are `unverified` |
| Board geometry | | Approximate (`board_layout.json`) |
| Title deeds ("bevis"), 28 | `images/plots` | **Transcribed** in `deeds.json`: price, building cost, rent with and without the building, loan (= redemption) value, buy-back value, ticket and entrance prices, ticket moves, inheritance tax, permit texts, Koncernen |
| Shares, 16 | `images/stocks` | **Transcribed** in `securities.json`, one entry per certificate (11 kinds) with face value, rate, dividend, buy-back and the squares they belong to. Two buy-back values look odd but are printed so (Sågverket 10 000 kr and AB Affärscentrum) |
| Bonds, 12 (numbered 1–12, rule t) | `images/bonds` | **Transcribed**: no. 1 is the free bond, 2–12 cost 50 kr (7–12 confirmed by the owner of the game, not photographed) |
| Finanstidningen headlines, 12 | `images/finanstidningen` | **Transcribed** and translated in `finanstidningen.json`; cards that stay face up are marked `staysFaceUp` |
| Börstips, 20 | `images/borstips` | **Transcribed** and translated in `borstips.json` |
| Bank envelopes, 6 | `images/deposit` | Only printed ”Insatt kapital i banken av spelare nr 1–6”; no rules |
| Banknotes | `images/money` | 10 000, 2 000, 1 000, 500, 200, 50 kr |
| Buildings | `images/houses` | 8 houses, 6 shops, 3 factories |
| Markers | `images/characters` | 6 pieces, plus 2 cars, 2 trains and 1 boat for tickets (rule f) |

## Rules compared with the engine

| Rule | Sheet | Engine today |
|------|-------|--------------|
| Players | 2–6 (7 if the banker does not play) | 2–6 ✔ |
| Start capital | 13 750 kr, one note of each value | ✔ |
| Object | Own all shares (not the free share), or be the last player left | ✔ |
| a) Buying plots, traffic and amusement places, shares | Only on bank squares 44–60 or square 30, before throwing; choose among **all** unowned ones | ✔ (”Buy from the bank”, also right after landing there). Site permits and ”Köpstopp” come in step 4 |
| a) Building | When passing or stopping on your own plot; costs on the deeds; any plot, no full series needed | ✔ One building per plot, 8 houses, 6 shops and 3 factories in the bank. Allowed until you end your turn (the sheet allows it until the next player throws) |
| a) Buying bonds | One bond on square 59, 60 or with ”Stora obligationsdragningen” | ✔ In the bank window, until the turn ends |
| b, c, n) Bank loans and buy-back | Mortgage house and shop plots and houses at any time (deed shows value); no rent while mortgaged; redeem on your turn; bank buys back plots, traffic and amusement places and shares | ✔ Mortgage at any time on your turn, redeem before throwing, sell at the deed prices (any loan is repaid from the price); no building on a mortgaged plot |
| m) Deposits | After the first lap; 10 % interest on full withdrawal or on square 60; one lap between deposit and withdrawal | ✔ In the bank (44–60) or at square 30. Interest is 10 % of the whole deposit, rounded down |
| d) Finanstidningen | Applies to all; some headlines stay face up until the next one (”Goda tider”, ”Dåliga tider”) | Real cards; only simple effects run, the rest are reported as not implemented ✘ |
| e) Börstips | Applies to the drawer only | Real cards; only cash and move effects run, the rest are reported as not implemented ✘ |
| f) Traffic places | Owner may sell a ticket to the bank; ticket adds steps (deed); Airport jumps to 44; change vehicle by paying the difference; vehicle returns at 44 | Charged as rent ✘ |
| g) Amusement places | Every non-owner pays entrance when someone stops there; money piles up until the owner lands there | Charged as rent ✘ |
| h) Site permits A and B | To the first player to stop there; effect on the deeds | Granted ✔; no effect yet |
| i) Prison | Square 45: do business first, then 2 throws in prison; income from players but not the bank | Moved to square 2 and skips 2 turns ✔; bank income not blocked ✘ |
| j) Inherited plot | Free to the first player to stop there; build on your turn; owner pays inheritance tax on landing (deed) | Not implemented ✘ |
| k) Sports cabin | Bought by the first player to land on 39 | ✔ Bought on landing; the shortcut to 51 comes in step 4 |
| o) Gratuity | Entering the bank (square 44): extra throw, 1 000 kr per pip; ”Goda tider” +5 000 kr; ”Dåliga tider” lowest die only | ✔ On any move from below 44 to 44 or beyond. The headline variants come in step 4 |
| p) Square 60 | Bond, interest and dividends; with ”Goda tider” for all players; auction if bonds run out | ✔ Interest, bank dividends (as on square 33) and one bond, for the player who lands there. ”Goda tider” comes in step 4 |
| r) Trading | No sales between players | ✔ (no trading) |
| s) Shareholder discount | 10 % off rent per share in that property (built plots only) | ✔ Shares count for the squares printed on them (Koncernen for 41–43) |
| t) Bond draws | Small draw on 59, great draw by headline; prize by dice (sum, highest, lowest); winning bonds return to the bank | ✔ Small draw pays 10 000, 5 000 and 3 000 kr; the great draw's prizes come from the card. With equal dice the third prize goes to the number below (two 1s: number 12), as printed |
| u) Bankruptcy | Bank buys up the property; creditor gets the cash | ✔ A debt is first covered automatically: deposit, then mortgages, then sales to the bank, smallest first |
| v) The group (Koncernen, 41–43) | Needs the 100 000 kr share and an industrial plot; forces sale of 41–43 to the bank | Not implemented ✘ |
| Square 46: bond auction | The bank sells one bond to the highest bidder | ✔ Every player bids once, in secret, at least 50 kr (the face value); ties go to the first bidder from the player on 46. With no bonds left nothing happens |
| x) Passing 60 | Stop on square 1 whatever the dice say, take a Börstips | ✔ (`stopAtStart`; first-lap rule from the board) |
| Cartel (optional addition) | Players may form a cartel against a dominant player | Not implemented (optional) |
| Rent | From the deeds, with and without buildings | ✔ House, shop and industrial plots. Traffic and amusement places pay tickets and entrance instead (step 4) |

Squares 55 and 56 hand out the free share and the free bond, which exist once each; nothing
happens while another player holds them.

Card effects are written as data in the card files (`effect.type`). The engine runs `cash`,
`cashAll`, `collectFromEach`, `payEach`, `moveTo` and `skipTurns`; the other types describe the
printed effect for the later steps and are reported as not implemented until then.

Board squares not covered by the sheet keep their printed text (`board.json`). Square 44
("Kontant inbetalning …") is also where the bank starts, so its effect and the gratuity both apply.
