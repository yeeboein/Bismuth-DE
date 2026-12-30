// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QStringList>

// Starting things. Apps get their own systemd scope (KIO does that), so they outlive the shell.
class Launcher : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    Q_INVOKABLE static bool app(const QString &desktopFile, const QStringList &urls = {}, const QString &dir = {});
    Q_INVOKABLE static void action(const QString &desktopFile, const QString &action);
    Q_INVOKABLE static void open(const QString &urlOrPath);
    Q_INVOKABLE static void run(const QStringList &command, const QString &dir = {});
    // Runs a shell command line in the user's terminal and leaves the terminal open.
    Q_INVOKABLE static void terminal(const QString &commandLine, const QString &dir = {});
    Q_INVOKABLE static void copy(const QString &text);
    // { name, icon, comment, actions: [{ id, name, icon }] }
    Q_INVOKABLE static QVariantMap info(const QString &desktopFile);
    Q_INVOKABLE static void settings(const QString &page = {});   // Bismuth's own
    Q_INVOKABLE static void kdeSettings(const QString &module);
};
