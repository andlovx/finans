// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The installer's control script (cmake/Packaging.cmake), only in the
// window (not with --confirm-command, nor in the maintenance tool):
//
// - a welcome on the first page in place of IFW's own;
// - a folder that already has Finans in it: IFW refuses to install there,
//   and an offline installer cannot update it, so the installer offers to
//   remove that installation first with its own maintenance tool. Settings
//   and saved games are elsewhere and stay.

var windows = systemInfo.productType === "windows";
var macos = systemInfo.kernelType === "darwin";

function Controller()
{
}

Controller.prototype.IntroductionPageCallback = function()
{
    if (!installer.isInstaller())
        return;
    var page = gui.currentPageWidget();
    if (page === null)
        return;
    page.MessageLabel.setText(
        "<p>Finans is the classic Swedish board game about plots, stocks and bonds. "
        + "Buy, build and trade your way to a fortune, against friends or the computer.</p>"
        + "<p>This wizard installs Finans on your computer. Click Next to begin.</p>");
}

// The maintenance tool of an installation in `dir`, or "" when there is
// none. "maintenancetool" is IFW's name, in installers before Finans named it.
function maintenanceTool(dir)
{
    var names = ["FinansMaintenanceTool", "maintenancetool"];
    for (var i = 0; i < names.length; ++i) {
        var tool = dir + "/" + names[i];
        if (windows)
            tool += ".exe";
        else if (macos)
            tool += ".app/Contents/MacOS/" + names[i];
        if (installer.fileExists(tool))
            return tool;
    }
    return "";
}

var lastAsked = "";

function checkTarget()
{
    if (!installer.isInstaller())
        return;
    var page = gui.pageById(QInstaller.TargetDirectory);
    var dir = page.TargetDirectoryLineEdit.text.replace(/[\\/]+$/, "");
    if (dir === "" || dir === lastAsked || !installer.fileExists(dir + "/components.xml"))
        return;
    var tool = maintenanceTool(dir);
    if (tool === "")
        return;
    lastAsked = dir;
    var answer = QMessageBox.question("finans.replace", "Finans is already installed",
        "Finans is already installed in " + dir + ".\n\n"
        + "Remove that installation first, and install this version in its place? "
        + "Your settings and saved games are kept.",
        QMessageBox.Yes | QMessageBox.No, QMessageBox.Yes);
    if (answer !== QMessageBox.Yes)
        return;
    if (installer.value("AllUsers") === "true") {
        // For all users: its own window, which asks for administrator
        // rights. Setup goes on once it is closed.
        installer.execute(tool, ["--start-uninstaller"]);
    } else {
        // Only for this user: without a window. Nothing to type in, so it
        // cannot wait for a password.
        installer.execute(tool, ["--default-answer", "--confirm-command", "purge"], "");
    }
    if (installer.fileExists(dir + "/components.xml")) {
        QMessageBox.warning("finans.replaceFailed", "Finans is still installed",
            "The installation in " + dir + " was not removed. Remove it with "
            + tool.replace(/.*[\\/]/, "") + " in that folder, or choose another folder.",
            QMessageBox.Ok);
        lastAsked = "";
    }
}

Controller.prototype.TargetDirectoryPageCallback = function()
{
    var page = gui.currentPageWidget();
    if (page === null)
        return;
    // Also for a folder typed or chosen with Browse.
    if (!this.watching) {
        page.TargetDirectoryLineEdit.textChanged.connect(checkTarget);
        this.watching = true;
    }
    lastAsked = "";
    checkTarget();
}
