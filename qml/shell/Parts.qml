// SPDX-License-Identifier: GPL-3.0-or-later
import QtQml

// Holds the parts of the shell. Not an Item: Qt keeps windows inside an Item hidden until that Item is itself in a window.
QtObject {
    default property list<QtObject> parts
}
