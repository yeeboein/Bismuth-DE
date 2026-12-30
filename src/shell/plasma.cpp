// SPDX-License-Identifier: GPL-3.0-or-later
#include "plasma.h"
#include <QStandardPaths>
#include <csignal>
#ifdef __linux__
#include <sys/prctl.h>
#endif

using namespace Qt::StringLiterals;

bool Plasma::installed() { return !QStandardPaths::findExecutable(u"plasmashell"_s).isEmpty(); }

Plasma::Plasma(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::ForwardedChannels);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(u"PLASMA_DEFAULT_SHELL"_s, u"org.kde.plasma.desktop"_s);   // Bismuth's own is only for the lock screen
    env.remove(u"QT_QUICK_CONTROLS_STYLE"_s);
    m_process.setProcessEnvironment(env);
#ifdef __linux__
    // If this program dies, Plasma's must not stay behind and get in the way of the next one.
    m_process.setChildProcessModifier([] { prctl(PR_SET_PDEATHSIG, SIGTERM); });
#endif
    m_again.setSingleShot(true);
    connect(&m_again, &QTimer::timeout, this, &Plasma::start);
    connect(&m_process, &QProcess::finished, this, [this] {
        if (!m_wanted)
            return;
        m_quickEnds = m_since.elapsed() < 10000 ? m_quickEnds + 1 : 0;
        if (m_quickEnds > 5) {
            qCritical("plasmashell keeps ending; giving up on it. Super+Space still opens Spotlight.");
            return;
        }
        m_again.start(300 * (1 << m_quickEnds));
    });
}

void Plasma::start()
{
    m_wanted = true;
    m_since.start();
    m_process.start(u"plasmashell"_s, {u"--no-respawn"_s, u"--shell-plugin"_s, u"org.kde.plasma.desktop"_s});
}

void Plasma::stop()
{
    m_wanted = false;
    m_again.stop();
    if (m_process.state() == QProcess::NotRunning)
        return;
    m_process.terminate();
    if (!m_process.waitForFinished(4000)) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}
