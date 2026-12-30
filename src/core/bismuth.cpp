// SPDX-License-Identifier: GPL-3.0-or-later
#include "bismuth.h"
#include "applier.h"
#include "config.h"
#include "finder.h"
#include "launcher.h"
#include "look.h"
#include "projects.h"
#include "system.h"
#include "tray.h"
#include <QCoreApplication>

namespace Bismuth
{
Config *config() { static auto *o = new Config({}, qApp); return o; }
Look *look() { static auto *o = new Look(config(), qApp); return o; }
Projects *projects() { static auto *o = new Projects(config(), qApp); return o; }
Finder *finder() { static auto *o = new Finder(config(), projects(), qApp); return o; }
System *system() { static auto *o = new System(config(), qApp); return o; }
Tray *tray() { static auto *o = new Tray(qApp); return o; }
Launcher *launcher() { static auto *o = new Launcher(qApp); return o; }
Applier *applier() { static auto *o = new Applier(config(), look(), qApp); return o; }
}
