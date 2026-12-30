// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QTimer>

// The KDE layout is not a copy of Plasma: it is Plasma. This runs plasmashell next to Bismuth's Spotlight, tiling and
// projects, starts it again if it crashes, and takes it down when the layout changes.
class Plasma : public QObject
{
    Q_OBJECT
public:
    explicit Plasma(QObject *parent = nullptr);
    ~Plasma() override { stop(); }
    static bool installed();
    void start();
    void stop();   // waits until it is gone

private:
    QProcess m_process;
    QElapsedTimer m_since;
    QTimer m_again;
    int m_quickEnds = 0;
    bool m_wanted = false;
};
