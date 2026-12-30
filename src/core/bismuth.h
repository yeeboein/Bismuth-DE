// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class Applier;
class Config;
class Finder;
class Launcher;
class Look;
class Projects;
class System;
class Tray;

// The one instance of each part in this program, made the first time something asks.
namespace Bismuth
{
Config *config();
Look *look();
Projects *projects();
Finder *finder();
System *system();
Tray *tray();
Launcher *launcher();
Applier *applier();
}
