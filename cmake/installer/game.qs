// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The game's component in the installer (cmake/Packaging.cmake).
//
// It asks who the game is for (the page in scope.ui): all users or only the
// one installing it. That choice sets the folder, where the Start menu
// shortcut (Windows) or the menu entry (Linux) goes, and IFW's AllUsers,
// which on Windows registers the uninstaller for the whole machine. All
// users needs administrator rights: IFW asks for them when the folder or an
// elevated operation needs them. On macOS the app in Applications is enough.
//
// Without a window, give AllUsers=true or AllUsers=false on the command
// line; left out, it is all users when run as administrator or root.

var windows = systemInfo.productType === "windows";
var macos = systemInfo.kernelType === "darwin";

// The folder for all users or for one, by default.
function defaultTarget(allUsers)
{
    if (windows) {
        return allUsers ? installer.value("ApplicationsDirX64") + "\\Finans"
                        : installer.environmentVariable("LOCALAPPDATA") + "\\Programs\\Finans";
    }
    if (macos)
        return allUsers ? "/Applications/Finans" : installer.value("HomeDir") + "/Applications/Finans";
    return allUsers ? "/opt/Finans" : installer.value("HomeDir") + "/Finans";
}

function samePath(a, b)
{
    var norm = function(p) { return p.replace(/\\/g, "/").replace(/\/+$/, "").toLowerCase(); };
    return norm(a) === norm(b);
}

function allUsers()
{
    return installer.value("AllUsers") === "true";
}

// Sets the choice, and the folder with it unless one was given elsewhere
// (--root, or typed on the folder page before going back).
function setAllUsers(all)
{
    var target = installer.value("TargetDir");
    if (target === "" || samePath(target, defaultTarget(!all)) || samePath(target, defaultTarget(all)))
        installer.setValue("TargetDir", defaultTarget(all));
    installer.setValue("AllUsers", all ? "true" : "false");
}

function Component()
{
    // The maintenance tool runs this too: there the choice is made.
    if (!installer.isInstaller())
        return;
    var given = installer.value("AllUsers");
    setAllUsers(given === "" ? installer.hasAdminRights() : given === "true");

    // The shortcut goes straight into the Start menu, so no folder to pick.
    installer.setDefaultPageVisible(QInstaller.StartMenuSelection, false);
    if (installer.isCommandLineInstance())
        return;
    installer.addWizardPage(component, "ScopePage", QInstaller.TargetDirectory);
    var page = component.userInterface("ScopePage");
    page.allUsersFolder.text = defaultTarget(true);
    page.onlyMeFolder.text = defaultTarget(false);
    page.allUsers.checked = allUsers();
    page.onlyMe.checked = !allUsers();
    page.allUsers.toggled.connect(function(checked) { setAllUsers(checked); });
}

// An operation, elevated for all users: their places need administrator
// rights.
function addOperation(args)
{
    if (allUsers())
        component.addElevatedOperation(args[0], args.slice(1));
    else
        component.addOperation(args[0], args.slice(1));
}

Component.prototype.createOperations = function()
{
    component.createOperations();
    if (windows) {
        var programs = installer.value(allUsers() ? "AllUsersStartMenuProgramsPath"
                                                  : "UserStartMenuProgramsPath");
        addOperation(["CreateShortcut",
                      "@TargetDir@/bin/finans.exe",
                      programs + "/Finans.lnk",
                      "workingDirectory=@TargetDir@/bin",
                      "iconPath=@TargetDir@/bin/finans.exe", "iconId=0",
                      "description=Finans"]);
    } else if (!macos) {
        // /usr/local/share/applications for all users (XDG_DATA_DIRS),
        // ~/.local/share/applications for one. Mkdir: not there on a new
        // account or system.
        var applications = allUsers() ? "/usr/local/share/applications"
                                      : "@HomeDir@/.local/share/applications";
        addOperation(["Mkdir", applications]);
        addOperation(["CreateDesktopEntry",
                      applications + "/se.finans.game.desktop",
                      "Type=Application\n"
                      + "Name=Finans\n"
                      + "Comment=A classic Swedish board game about plots, stocks and bonds\n"
                      + "Comment[sv]=Ett klassiskt svenskt brädspel om tomter, aktier och obligationer\n"
                      + "Exec=\"@TargetDir@/bin/finans\"\n"
                      + "Icon=@TargetDir@/share/icons/hicolor/512x512/apps/se.finans.game.png\n"
                      + "Terminal=false\n"
                      + "Categories=Game;BoardGame;\n"
                      + "StartupWMClass=finans\n"]);
    }
}
