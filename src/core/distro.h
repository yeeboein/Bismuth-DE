// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QStringList>

// What the operating system adds to Bismuth: its name, its defaults, its own settings pages, or a settings app that
// replaces Bismuth's. Read from distro.d/*.json in /usr/share/bismuth, /etc/bismuth and ~/.config/bismuth, in that order;
// later files win. docs/DISTROS.md explains the format.
struct Distro {
    static Distro load(const QString &userDir);
    static QStringList folders(const QString &userDir);

    QJsonObject about;            // name, logo, version, website, support, text
    QStringList settingsApp;      // the command to run instead of bismuth-settings
    QJsonObject defaults;
    QSet<QString> locked, hidden, hiddenPages;
    QJsonArray looks;
    QJsonArray pages;             // name, icon, after, text, qml, actions; without their settings...
    QJsonArray settings;          // ...which are here, in the same form as in schema.json
};
