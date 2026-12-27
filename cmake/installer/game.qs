// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The game's component in the installer (cmake/Packaging.cmake): a shortcut
// in the Start menu on Windows, a menu entry on Linux. On macOS the app is
// in Applications, which is enough. The maintenance tool removes them again.

function Component()
{
}

Component.prototype.createOperations = function()
{
    component.createOperations();
    if (systemInfo.productType === "windows") {
        component.addOperation("CreateShortcut",
                               "@TargetDir@/bin/finans.exe",
                               "@StartMenuDir@/Finans.lnk",
                               "workingDirectory=@TargetDir@/bin",
                               "iconPath=@TargetDir@/bin/finans.exe", "iconId=0",
                               "description=Finans");
    } else if (systemInfo.kernelType === "linux") {
        // Not there on a new account.
        component.addOperation("Mkdir", "@HomeDir@/.local/share/applications");
        component.addOperation("CreateDesktopEntry",
                               "@HomeDir@/.local/share/applications/se.finans.game.desktop",
                               "Type=Application\n"
                               + "Name=Finans\n"
                               + "Comment=A classic Swedish board game about plots, stocks and bonds\n"
                               + "Comment[sv]=Ett klassiskt svenskt brädspel om tomter, aktier och obligationer\n"
                               + "Exec=\"@TargetDir@/bin/finans\"\n"
                               + "Icon=@TargetDir@/share/icons/hicolor/512x512/apps/se.finans.game.png\n"
                               + "Terminal=false\n"
                               + "Categories=Game;BoardGame;\n"
                               + "StartupWMClass=finans\n");
    }
}
