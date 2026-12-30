// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QTimer>
class Config;
class Look;

// Carries the look out of the shell: app colours, icons, fonts, window frames, terminal, lock screen.
// The first time, it keeps a copy of every file it is about to touch, so "bismuth-ctl restore-kde" can put them back.
class Applier : public QObject
{
    Q_OBJECT
public:
    Applier(Config *config, Look *look, QObject *parent = nullptr);
    void applyNow();
    static bool restore(const QString &configDir);
    // For the login and boot screens, which belong to the system: asks for the password.
    Q_INVOKABLE void applySystem();

Q_SIGNALS:
    void systemDone(bool ok, const QString &message);

private:
    void backUp();
    // Whose colours, or whose frames, are in KDE's files now. KDE's are kept aside while Bismuth's are in.
    void handOver(const QString &what, bool ours);
    void colours();
    void kwin();
    void terminal();
    void lockScreen();
    Config *m_config;
    Look *m_look;
    QTimer m_soon;
    bool m_wasOurs = false;
};
