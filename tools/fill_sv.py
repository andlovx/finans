#!/usr/bin/env python3
"""Fills src/app/i18n/finans_sv.ts with Swedish translations from SV below.

Run after `cmake --build <dir> --target update_translations` has added new
strings. Strings without an entry are left unfinished for Qt Linguist.
"""
import re
import sys
from pathlib import Path
from xml.sax.saxutils import escape, unescape

TS = Path(__file__).resolve().parent.parent / "src" / "app" / "i18n" / "finans_sv.ts"

SV = {
    "%1 % · dividend %2": "%1 % · utdelning %2",
    "%1 bought a share: %2.": "%1 köpte en aktie: %2.",
    "%1 built a factory on %2 for %3.": "%1 byggde en fabrik på %2 för %3.",
    "%1 built a house on %2 for %3.": "%1 byggde ett hus på %2 för %3.",
    "%1 built a shop on %2 for %3.": "%1 byggde en affär på %2 för %3.",
    "%1 owns shares in %2 and gets %3 % off the rent.": "%1 äger aktier i %2 och får %3 % avdrag på hyran.",
    "%1 sold %2 to the bank for %3.": "%1 sålde %2 till banken för %3.",
    "%1 × %2": "%1 × %2",
    "%1 × %2, %3 (%4 % dividend)": "%1 × %2, %3 (%4 % utdelning)",
    "%1 — %2:%3 (%4 players%5)": "%1 — %2:%3 (%4 spelare%5)",
    "%1's turn": "%1s tur",
    "%1's turn.": "%1s tur.",
    "%1 bought %2 for %3.": "%1 köpte %2 för %3.",
    "%1 cannot afford %2.": "%1 har inte råd med %2.",
    "%1 completed lap %2.": "%1 fullbordade varv %2.",
    "%1 declined to buy %2.": "%1 avstod från att köpa %2.",
    "%1 drew %2: %3": "%1 tog %2: %3",
    "%1 is bankrupt!": "%1 har gått i konkurs!",
    "%1 is in prison and misses %2 throws.": "%1 sitter i fängelse och står över %2 kast.",
    "%1 may buy %2 for %3.": "%1 får köpa %2 för %3.",
    "%1 misses a throw.": "%1 står över ett kast.",
    "%1 moved to %2.": "%1 flyttade till %2.",
    "%1 must complete a lap before taking cards.": "%1 måste gå ett varv innan kort får tas.",
    "%1 paid %2 (%3).": "%1 betalade %2 (%3).",
    "%1 paid %2 to %3 (%4).": "%1 betalade %2 till %3 (%4).",
    "%1 received %2 (%3).": "%1 fick %2 (%3).",
    "%1 received a bond.": "%1 fick en obligation.",
    "%1 received a share.": "%1 fick en aktie.",
    "%1 received site permit %2.": "%1 fick platsbevis %2.",
    "%1 rolled %2.": "%1 slog %2.",
    "%1 throws again.": "%1 slår igen.",
    "%1 wins!": "%1 vinner!",
    "%1, %2": "%1, %2",
    "A factory on %1": "En fabrik på %1",
    "A house on %1": "Ett hus på %1",
    "A shop on %1": "En affär på %1",
    "Add computer": "Lägg till dator",
    "Add player": "Lägg till spelare",
    "Add the players sitting at this computer and any computer players. Others join over the network from their own computers.":
        "Lägg till spelarna vid den här datorn och eventuella datorspelare. Andra ansluter över nätverket från sina egna datorer.",
    "A player must complete one lap before taking a card for the first time":
        "Spelare skall gå ett varv innan han får taga ett kort första gången",
    "Assets": "Tillgångar",
    "Back": "Tillbaka",
    "Back to menu": "Till menyn",
    "Blue car": "Blå bil",
    "Bonds": "Obligationer",
    "Build": "Bygg",
    "Buy from the bank": "Köp av banken",
    "Buy from the bank…": "Köp av banken…",
    "Börstips": "Börstips",
    "BÖRSTIPS": "BÖRSTIPS",
    "Buy": "Köp",
    "Buy %1 for %2?": "Köpa %1 för %2?",
    "card": "kort",
    "Cash": "Kontanter",
    "cash call": "kontant inbetalning",
    "Cash: %1": "Kontanter: %1",
    "Clear train": "Genomskinligt tåg",
    "(computer)": "(dator)",
    "Close": "Stäng",
    "Computer": "Dator",
    "Computer %1": "Dator %1",
    "Computer is thinking...": "Datorn tänker...",
    "Connected. Waiting for the host to start the game.": "Ansluten. Väntar på att värden startar spelet.",
    "Connecting to %1:%2...": "Ansluter till %1:%2...",
    "Could not start server: %1": "Kunde inte starta servern: %1",
    "Deposited in the bank": "Insatt i banken",
    "Director": "Regi",
    "Disconnected from server": "Frånkopplad från servern",
    "dividend": "utdelning",
    "End turn": "Avsluta tur",
    "Entrance %1": "Inträde %1",
    "Events": "Händelser",
    "Finanstidningen": "Finanstidningen",
    "FINANSTIDNINGEN": "FINANSTIDNINGEN",
    "Follow": "Följ",
    "Free": "Fri",
    "Free share in %1": "Gratisaktie i %1",
    "Full screen": "Helskärm",
    "Game over": "Spelet är slut",
    "Game over! %1 owns all the shares and wins.": "Spelet är slut! %1 äger alla aktier och vinner.",
    "Game over! %1 wins.": "Spelet är slut! %1 vinner.",
    "Games found on the local network:": "Spel i det lokala nätverket:",
    "Host a LAN game": "Var värd för ett nätverksspel",
    "Host LAN game": "Starta nätverksspel",
    "Houses: %1": "Hus: %1",
    "Human": "Människa",
    " · in prison (%1)": " · i fängelse (%1)",
    "Join": "Anslut",
    "Join a LAN game": "Anslut till ett nätverksspel",
    "Join LAN game": "Anslut till nätverksspel",
    "Language": "Språk",
    "Language:": "Språk:",
    "Leave": "Lämna",
    "Leave game…": "Lämna spelet…",
    "Leave the game?": "Lämna spelet?",
    "Lobby": "Väntrum",
    "Marker:": "Spelpjäs:",
    "Menu": "Meny",
    "New local game": "Nytt spel på den här datorn",
    "No. %1": "Nr %1",
    "No. %1 (free bond)": "Nr %1 (gratisobligation)",
    "No thanks": "Nej tack",
    "None": "Inga",
    "Open table": "Öppna bordet",
    "Orange airplane": "Orange flygplan",
    "Others can join on port %1.": "Andra kan ansluta på port %1.",
    "Overview": "Översikt",
    "Owner: %1": "Ägare: %1",
    "Player": "Spelare",
    "Player %1": "Spelare %1",
    "Players": "Spelare",
    "Players take turns at this computer. Computer players move on their own.":
        "Spelarna turas om vid den här datorn. Datorspelare flyttar själva.",
    "Plots %1 · Shares %2 · Bonds %3": "Tomter %1 · Aktier %2 · Obligationer %3",
    "Plots (%1)": "Tomter (%1)",
    "Plots and buildings at cost, shares and bonds at face value.": "Tomter och byggnader till inköpspris, aktier och obligationer till nominellt värde.",
    "Plots and places": "Tomter och platser",
    "Plots at purchase price, shares and bonds at face value. Houses are not included.":
        "Tomter till inköpspris, aktier och obligationer till nominellt värde. Hus ingår inte.",
    "Plots, shares and bonds": "Tomter, aktier och obligationer",
    "Port:": "Port:",
    "Price: %1": "Pris: %1",
    "Quit": "Avsluta",
    "Quit Finans?": "Avsluta Finans?",
    "Red train": "Rött tåg",
    "rent": "hyra",
    "Rent %1": "Hyra %1",
    "Rent then %1": "Hyran blir då %1",
    "Rent with a factory: %1": "Hyra med fabrik: %1",
    "Rent with a house: %1": "Hyra med hus: %1",
    "Rent with a shop: %1": "Hyra med affär: %1",
    "Roll": "Slå",
    "(Rule text not yet verified)": "(Regeltexten är inte kontrollerad ännu)",
    "Rules": "Regler",
    "Searching...": "Söker...",
    "Server:": "Server:",
    "Shares": "Aktier",
    "Shortcut: %1": "Kortkommando: %1",
    "Shortcut: T": "Kortkommando: T",
    "Show assets": "Visa tillgångar",
    "Site permits": "Platsbevis",
    "Spectator": "Åskådare",
    "square %1": "ruta %1",
    "Square %1": "Ruta %1",
    "(Square %1: rule not implemented yet.)": "(Ruta %1: regeln är inte implementerad ännu.)",
    ", started": ", startat",
    "Start game": "Starta spelet",
    "Starting local server...": "Startar lokal server...",
    "Teal boat": "Turkos båt",
    "the bank": "banken",
    "The game has started.": "Spelet har börjat.",
    "(This card's effect is not implemented yet.)": "(Kortets effekt är inte implementerad ännu.)",
    "Ticket %1": "Biljett %1",
    "Tilt": "Luta",
    "Total": "Totalt",
    "View": "Visa",
    "Waiting for another player": "Väntar på en annan spelare",
    "Waiting for players on port %1": "Väntar på spelare på port %1",
    "with a factory": "med fabrik",
    "with a house": "med hus",
    "with a shop": "med affär",
    "Yellow car": "Gul bil",
    "Your move": "Ditt drag",
    "Your name:": "Ditt namn:",
}

# One <message>: the match must not run on into the next one. Entries that
# lupdate marked vanished or obsolete are left alone.
MESSAGE = re.compile(
    r"(<source>)(.*?)(</source>(?:(?!</message>).)*?<translation)( type=\"(\w+)\")?(>)(.*?)(</translation>)", re.S)


def main() -> int:
    text = TS.read_text(encoding="utf-8")
    missing = []

    def repl(m: re.Match) -> str:
        if m.group(5) in ("vanished", "obsolete"):
            return m.group(0)
        source = unescape(m.group(2), {"&apos;": "'", "&quot;": '"'})
        sv = SV.get(source)
        if sv is None:
            missing.append(source)
            return m.group(0)
        return f"{m.group(1)}{m.group(2)}{m.group(3)}>{escape(sv)}{m.group(8)}"

    TS.write_text(MESSAGE.sub(repl, text), encoding="utf-8")
    for s in missing:
        print(f"untranslated: {s}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
