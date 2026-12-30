// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QList>
#include <QString>
#include <QStringList>

// What a window's program is doing, read from /proc. Only ever your own processes.
namespace ProcInfo
{
struct Terminal {
    QString cwd;
    QStringList command;   // running in front, empty if it's just the prompt
};
QStringList commandLine(qint64 pid);
QString cwd(qint64 pid);
QList<qint64> descendants(qint64 pid);
Terminal terminal(qint64 pid);
// TCP ports this process or its children listen on: how a dev server is recognised.
QList<int> listeningPorts(qint64 pid);
// Commands that are safe and expected to start again: dev servers, watchers, editors.
bool isServer(const QStringList &command);
}
