// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import Finans

// What a square is and how it stands, from its deed and the game: kind,
// note, price and rents, owner, building and loan. `detailed` adds the rest
// of the deed: what building costs, tickets and entrance, inheritance tax,
// the bank loan and buy-back, the deed's text. Shown by the square's details
// (SquareInfoPopup). Without the details, for the card in the driver's seat
// (DriverSquareInfo), only what counts on landing: the note, and the price
// if nobody owns it, or the owner and the rent that applies.
ColumnLayout {
    id: facts
    property int number: 0
    // The player whose shares may take off the rent (rule s), or -1.
    property int viewer: -1
    property bool detailed: true
    spacing: 4

    readonly property var sq: number > 0 ? GameController.square(number) : ({})
    readonly property var ownerId: number > 0 ? GameController.owners[number] : undefined
    readonly property var owner: ownerId !== undefined ? GameController.players[ownerId] : undefined
    readonly property bool built: number > 0 && GameController.buildings[number] !== undefined && !!sq.building
    readonly property double loanNow: number > 0 ? GameController.mortgages[number] || 0 : 0
    readonly property double pool: number > 0 ? GameController.pools[number] || 0 : 0
    // Rule s: what the viewer's shares in the plot take off the rent with
    // a building, in percent; not on the viewer's own plot.
    readonly property int discount: {
        if (number <= 0 || viewer < 0 || !(sq.rentBuilt > 0) || GameController.players.length === 0
            || ownerId === viewer)
            return 0
        return GameController.shareDiscount(number, viewer)
    }
    function money(a) { return GameController.formatMoney(a || 0) }

    function kindName(kind) {
        switch (kind) {
        case "residential": return qsTr("House plot")
        case "commercial": return qsTr("Shop plot")
        case "industrial": return qsTr("Industrial plot")
        default: return ""
        }
    }
    function rentText(building, amount) {
        switch (building) {
        case "house": return qsTr("Rent with a house: %1").arg(money(amount))
        case "shop": return qsTr("Rent with a shop: %1").arg(money(amount))
        case "factory": return qsTr("Rent with a factory: %1").arg(money(amount))
        default: return ""
        }
    }
    function builtText(building) {
        switch (building) {
        case "house": return qsTr("With a house")
        case "shop": return qsTr("With a shop")
        case "factory": return qsTr("With a factory")
        default: return ""
        }
    }
    function buildCostText(building, amount) {
        switch (building) {
        case "house": return qsTr("A house costs %1").arg(money(amount))
        case "shop": return qsTr("A shop costs %1").arg(money(amount))
        case "factory": return qsTr("A factory costs %1").arg(money(amount))
        default: return ""
        }
    }
    function loanBuiltText(building, amount) {
        switch (building) {
        case "house": return qsTr("Bank loan with a house: %1").arg(money(amount))
        case "shop": return qsTr("Bank loan with a shop: %1").arg(money(amount))
        case "factory": return qsTr("Bank loan with a factory: %1").arg(money(amount))
        default: return ""
        }
    }
    function buyBackBuiltText(building, amount) {
        switch (building) {
        case "house": return qsTr("The bank buys it back with a house for %1").arg(money(amount))
        case "shop": return qsTr("The bank buys it back with a shop for %1").arg(money(amount))
        case "factory": return qsTr("The bank buys it back with a factory for %1").arg(money(amount))
        default: return ""
        }
    }

    component Line: Text {
        Layout.fillWidth: true
        visible: text.length > 0
        wrapMode: Text.WordWrap
        color: Theme.surfaceText
        font.pixelSize: 14
    }
    // A heading over a group of lines in the details.
    component Heading: Text {
        Layout.fillWidth: true
        Layout.topMargin: 6
        color: Theme.surfaceTextDim
        font.pixelSize: 12
        font.bold: true
        font.capitalization: Font.AllUppercase
    }

    Line {
        text: facts.detailed ? facts.kindName(facts.sq.kind) : ""
        color: Theme.surfaceTextDim
        font.pixelSize: 13
    }
    Line { text: facts.sq.note || "" }
    Line {
        text: facts.sq.price > 0 && (facts.detailed || facts.owner === undefined)
              ? qsTr("Price: %1").arg(facts.money(facts.sq.price)) : ""
    }
    // The deed's rents; the one that does not apply now is dimmed. Without
    // the details, only the one that applies, on an owned plot.
    readonly property bool rentsShown: detailed || owner !== undefined
    Line {
        text: facts.sq.rent > 0 && (facts.detailed || (facts.rentsShown && !facts.built))
              ? qsTr("Rent: %1").arg(facts.money(facts.sq.rent)) : ""
        color: facts.built ? Theme.surfaceTextDim : Theme.surfaceText
    }
    Line {
        text: facts.sq.rentBuilt > 0 && (facts.detailed || (facts.rentsShown && facts.built && facts.discount === 0))
              ? facts.rentText(facts.sq.building, facts.sq.rentBuilt) : ""
        color: facts.built ? Theme.surfaceText : Theme.surfaceTextDim
    }
    Line {
        text: facts.discount > 0 && (facts.detailed || (facts.rentsShown && facts.built))
              ? qsTr("Share discount −%1 %: %2").arg(facts.discount)
                .arg(facts.money(Math.floor((facts.sq.rentBuilt || 0) * (100 - facts.discount) / 100)))
              : ""
        color: facts.built ? Theme.surfaceText : Theme.surfaceTextDim
    }

    // The rest of the deed.
    Line {
        text: facts.detailed && facts.sq.buildCost > 0 ? facts.buildCostText(facts.sq.building, facts.sq.buildCost) : ""
    }
    Line {
        text: facts.detailed && (facts.sq.ticket > 0 || facts.sq.ticketOwned > 0)
              ? qsTr("Ticket: %1 from the bank, %2 from an owner").arg(facts.money(facts.sq.ticket)).arg(facts.money(facts.sq.ticketOwned))
              : ""
    }
    Line {
        text: facts.detailed && (facts.sq.entrance > 0 || facts.sq.entranceOwned > 0)
              ? qsTr("Entrance: %1 while the bank owns it, %2 once owned").arg(facts.money(facts.sq.entrance)).arg(facts.money(facts.sq.entranceOwned))
              : ""
    }
    Line {
        text: facts.detailed && facts.pool > 0 ? qsTr("Entrance waiting on the square: %1").arg(facts.money(facts.pool)) : ""
    }
    Line {
        text: facts.detailed && facts.sq.inheritanceTax > 0 ? qsTr("Inheritance tax: %1").arg(facts.money(facts.sq.inheritanceTax)) : ""
    }
    Heading {
        visible: facts.detailed && facts.sq.deed === true && (facts.sq.price > 0 || facts.sq.buyBack > 0 || facts.sq.buyBackBuilt > 0)
        text: qsTr("Bank")
    }
    Line {
        text: !facts.detailed || facts.sq.deed !== true ? ""
              : facts.sq.loan > 0 ? qsTr("Bank loan: %1").arg(facts.money(facts.sq.loan))
              : facts.sq.price > 0 || facts.sq.buyBack > 0 || facts.sq.buyBackBuilt > 0 ? qsTr("Cannot be mortgaged") : ""
        color: facts.sq.loan > 0 ? Theme.surfaceText : Theme.surfaceTextDim
    }
    Line {
        text: facts.detailed && facts.sq.loanBuilt > 0 ? facts.loanBuiltText(facts.sq.building, facts.sq.loanBuilt) : ""
    }
    Line {
        text: !facts.detailed || facts.sq.deed !== true ? ""
              : facts.sq.buyBack > 0 ? qsTr("The bank buys it back for %1").arg(facts.money(facts.sq.buyBack))
              : facts.sq.buyBackBuilt > 0 ? qsTr("The bank buys it back only with a building")
              : facts.sq.price > 0 ? qsTr("The bank does not buy it back") : ""
        color: facts.sq.buyBack > 0 || facts.sq.buyBackBuilt > 0 ? Theme.surfaceText : Theme.surfaceTextDim
    }
    Line {
        text: facts.detailed && facts.sq.buyBackBuilt > 0 ? facts.buyBackBuiltText(facts.sq.building, facts.sq.buyBackBuilt) : ""
    }
    Line {
        Layout.topMargin: 4
        text: facts.detailed ? facts.sq.deedText || "" : ""
        color: Theme.surfaceTextDim
        font.italic: true
    }

    // What happens on the square, from the rule sheet.
    readonly property var rules: detailed && number > 0 ? GameController.squareRules(number) : []
    Heading {
        visible: facts.rules.length > 0 && facts.sq.deed === true
        text: qsTr("Rules")
    }
    Repeater {
        model: facts.rules
        Line {
            required property string modelData
            text: modelData
        }
    }

    // A site permit square: who holds the permit now.
    readonly property var permitHolder: {
        if (!sq.permit)
            return undefined
        const ps = GameController.players
        for (let i = 0; i < ps.length; ++i) {
            if (!ps[i].bankrupt && (ps[i].permits || "").split(", ").includes(sq.permit))
                return ps[i]
        }
        return undefined
    }

    // How it stands now.
    Heading {
        visible: facts.detailed && (facts.owner !== undefined || !!facts.sq.permit)
        text: qsTr("Now")
    }
    // Long texts wrap: unwrapped, they would widen the dialog past its frame.
    RowLayout {
        Layout.fillWidth: true
        visible: facts.detailed && !!facts.sq.permit
        spacing: 6
        Rectangle {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 5
            visible: facts.permitHolder !== undefined
            implicitWidth: 10
            implicitHeight: 10
            radius: 5
            color: facts.permitHolder ? GameController.markerColor(facts.permitHolder.marker) : Theme.surfaceBorder
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: !facts.permitHolder ? qsTr("In the bank, free to the next player to stop here")
                  : (facts.permitHolder.permitsInUse || "").split(", ").includes(facts.sq.permit)
                    ? qsTr("Held by %1, used this turn: back to the bank when it ends").arg(facts.permitHolder.name)
                    : qsTr("Held by %1").arg(facts.permitHolder.name)
            color: Theme.surfaceText
            font.pixelSize: 14
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: facts.owner !== undefined
        spacing: 6
        Rectangle {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 5
            implicitWidth: 10
            implicitHeight: 10
            radius: 5
            color: facts.owner && facts.owner.marker ? GameController.markerColor(facts.owner.marker) : Theme.surfaceBorder
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: facts.owner ? qsTr("Owner: %1").arg(facts.owner.name) : ""
            color: Theme.surfaceText
            font.pixelSize: 14
        }
    }
    Line { text: facts.detailed && facts.built ? facts.builtText(facts.sq.building) : "" }
    Line {
        text: facts.loanNow <= 0 ? "" : facts.detailed ? qsTr("Mortgaged for %1").arg(facts.money(facts.loanNow)) : qsTr("Mortgaged")
        color: Theme.surfaceNegative
    }
}
