// SPDX-License-Identifier: GPL-3.0-or-later
#include "system.h"
#include "config.h"
#include <KIO/CopyJob>
#include <KIO/EmptyTrashJob>
#include <KIO/Global>
#include <KUser>
#include <QDBusPendingCall>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QProcess>
#include <QSettings>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <sys/inotify.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

static void call(const QString &service, const QString &path, const QString &interface, const QString &method, const QVariantList &args = {})
{
    auto m = QDBusMessage::createMethodCall(service, path, interface, method);
    m.setArguments(args);
    QDBusConnection::sessionBus().asyncCall(m);
}

static QString trashDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/Trash/files"_s;
}

System::System(Config *config, QObject *parent)
    : QObject(parent)
    , m_config(config)
{
    m_stats.setInterval(2000);
    connect(&m_stats, &QTimer::timeout, this, &System::readStats);
    m_cameraSoon.setSingleShot(true);
    m_cameraSoon.setInterval(400);
    connect(&m_cameraSoon, &QTimer::timeout, this, &System::findCameraUsers);
    watchCamera();
    checkTrash();
    QDBusConnection::sessionBus().connect({}, {}, u"com.canonical.Unity.LauncherEntry"_s, u"Update"_s, this, SLOT(launcherEntry(QString, QVariantMap)));
}

// ---- camera and bin: the kernel tells us when something changes, so nothing is polled -----------------------------
void System::watchCamera()
{
    m_inotify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (m_inotify < 0)
        return;
    const auto devices = QDir(u"/dev"_s).entryList({u"video*"_s}, QDir::System);
    for (const auto &d : devices)
        inotify_add_watch(m_inotify, QFile::encodeName(u"/dev/"_s + d).constData(), IN_OPEN | IN_CLOSE);
    QDir().mkpath(trashDir());
    inotify_add_watch(m_inotify, QFile::encodeName(trashDir()).constData(), IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO);
    auto *n = new QSocketNotifier(m_inotify, QSocketNotifier::Read, this);
    connect(n, &QSocketNotifier::activated, this, [this] {
        char buffer[4096];
        while (read(m_inotify, buffer, sizeof buffer) > 0) { }
        m_cameraSoon.start();
    });
    m_cameraSoon.start();
}

void System::findCameraUsers()
{
    checkTrash();
    QStringList users;
    const auto pids = QDir(u"/proc"_s).entryList(QDir::Dirs);
    for (const auto &pid : pids) {
        if (!pid[0].isDigit() || pid.toInt() == getpid())
            continue;
        const QDir fds(u"/proc/%1/fd"_s.arg(pid));
        const auto links = fds.entryList(QDir::System | QDir::Files);
        for (const auto &l : links) {
            if (!QFile::symLinkTarget(fds.filePath(l)).startsWith(u"/dev/video"))
                continue;
            QFile comm(u"/proc/%1/comm"_s.arg(pid));
            const QString name = comm.open(QIODevice::ReadOnly) ? QString::fromLocal8Bit(comm.readAll()).trimmed() : pid;
            // PipeWire keeps cameras open to list them; it isn't watching you.
            if (!users.contains(name) && name != u"wireplumber" && name != u"pipewire")
                users << name;
            break;
        }
    }
    if (users != m_camera) {
        m_camera = users;
        Q_EMIT cameraChanged();
    }
}

void System::checkTrash()
{
    const bool full = !QDir(trashDir()).isEmpty();
    if (full != m_trash) {
        m_trash = full;
        Q_EMIT trashChanged();
    }
}

void System::emptyTrash()
{
    KIO::emptyTrash();
}

// ---- processor and memory, only while something shows them --------------------------------------------------------
void System::setWatchStats(bool on)
{
    if (on == m_stats.isActive())
        return;
    on ? m_stats.start() : m_stats.stop();
    if (on)
        readStats();
}

void System::readStats()
{
    if (QFile f(u"/proc/stat"_s); f.open(QIODevice::ReadOnly)) {
        const auto n = f.readLine().simplified().split(' ');
        qint64 all = 0;
        for (int i = 1; i < 9; ++i)
            all += n.value(i).toLongLong();
        const qint64 idle = n.value(4).toLongLong() + n.value(5).toLongLong();
        if (all > m_lastAll && m_lastAll)
            m_cpu = 1.0 - double(idle - m_lastIdle) / double(all - m_lastAll);
        m_lastAll = all;
        m_lastIdle = idle;
    }
    if (QFile f(u"/proc/meminfo"_s); f.open(QIODevice::ReadOnly)) {
        qint64 available = 0;
        const auto lines = f.readAll().split('\n');
        for (const auto &l : lines) {
            if (l.startsWith("MemTotal:"))
                m_total = l.simplified().split(' ').value(1).toLongLong();
            else if (l.startsWith("MemAvailable:"))
                available = l.simplified().split(' ').value(1).toLongLong();
        }
        m_used = m_total - available;
        m_memory = m_total ? double(m_used) / double(m_total) : 0;
    }
    Q_EMIT statsChanged();
}

QString System::memoryText() const
{
    return tr("%1 of %2 GB").arg(m_used / 1048576.0, 0, 'f', 1).arg(m_total / 1048576.0, 0, 'f', 1);
}

// ---- badges (the Unity launcher protocol Discord, Telegram, Thunderbird and browsers use) -------------------------
void System::launcherEntry(const QString &uri, const QVariantMap &p)
{
    const QString app = QString(uri).remove(u"application://"_s).remove(u".desktop"_s);
    QVariantMap b = m_badges[app].toMap();
    if (p.contains(u"count"_s) || p.contains(u"count-visible"_s))
        b[u"count"_s] = p.value(u"count-visible"_s, true).toBool() ? p.value(u"count"_s, b[u"count"_s]) : 0;
    if (p.contains(u"progress"_s) || p.contains(u"progress-visible"_s))
        b[u"progress"_s] = p.value(u"progress-visible"_s, true).toBool() ? p.value(u"progress"_s, b[u"progress"_s]).toDouble() : 0.0;
    if (p.contains(u"urgent"_s))
        b[u"urgent"_s] = p[u"urgent"_s];
    m_badges[app] = b;
    Q_EMIT badgesChanged();
}

// ---- KWin ---------------------------------------------------------------------------------------------------------
void System::tilingState(const QString &desktop, bool on)
{
    if (m_tiled.contains(desktop) == on)
        return;
    on ? (void)m_tiled.append(desktop) : (void)m_tiled.removeAll(desktop);
    Q_EMIT tilingChanged();
    Q_EMIT osd(u"tiling"_s, u"view-grid"_s, -1, on ? tr("Tiling this workspace") : tr("Windows float again"));
}

void System::invokeKWin(const QString &shortcut)
{
    call(u"org.kde.kglobalaccel"_s, u"/component/kwin"_s, u"org.kde.kglobalaccel.Component"_s, u"invokeShortcut"_s, {shortcut});
}

void System::toggleTiling() { invokeKWin(u"BismuthTilingToggle"_s); }

void System::setDesktop(const QString &id)
{
    call(u"org.kde.KWin"_s, u"/VirtualDesktopManager"_s, u"org.freedesktop.DBus.Properties"_s, u"Set"_s,
         {u"org.kde.KWin.VirtualDesktopManager"_s, u"current"_s, QVariant::fromValue(QDBusVariant(id))});
}

// ---- session ------------------------------------------------------------------------------------------------------
void System::lock() { call(u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s, u"org.freedesktop.ScreenSaver"_s, u"Lock"_s); }

void System::leave(const QString &how)
{
    if (how == u"suspend") {
        auto m = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, u"Suspend"_s);
        m << true;
        QDBusConnection::systemBus().asyncCall(m);
        return;
    }
    // KDE's own prompt: it asks, counts down, and lets apps save.
    const QString method = how == u"shutdown" ? u"promptShutDown"_s : how == u"reboot" ? u"promptReboot"_s : u"promptLogout"_s;
    call(u"org.kde.LogoutPrompt"_s, u"/LogoutPrompt"_s, u"org.kde.LogoutPrompt"_s, method);
}

void System::setBluetooth(bool on)
{
    QProcess::startDetached(u"bluetoothctl"_s, {u"power"_s, on ? u"on"_s : u"off"_s});
}

QString System::userName() const
{
    const KUser u;
    const QString full = u.property(KUser::FullName).toString();
    return full.isEmpty() ? u.loginName() : full;
}

QString System::userPicture() const { return KUser().faceIconPath(); }

// ---- lists for the settings app -----------------------------------------------------------------------------------
QStringList System::fonts(bool mono) const
{
    QStringList out;
    const auto all = QFontDatabase::families();
    for (const auto &f : all)
        if (!QFontDatabase::isPrivateFamily(f) && (!mono || QFontDatabase::isFixedPitch(f)))
            out << f;
    return out;
}

QUrl System::locate(const QString &file) { return QUrl::fromLocalFile(QStandardPaths::locate(QStandardPaths::GenericDataLocation, file)); }

QVariantList System::cursorThemes() const
{
    QVariantList out;
    QSet<QString> seen;
    const auto dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"icons"_s, QStandardPaths::LocateDirectory) + QStringList{QDir::homePath() + u"/.icons"_s};
    for (const auto &d : dirs)
        for (const auto &t : QDir(d).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (seen.contains(t) || !QFile::exists(d + u'/' + t + u"/cursors"_s))
                continue;
            seen << t;
            const QString name = QSettings(d + u'/' + t + u"/index.theme"_s, QSettings::IniFormat).value(u"Icon Theme/Name"_s).toString();
            out << QVariantMap{{u"id"_s, t}, {u"name"_s, name.isEmpty() ? t : name}};
        }
    return out;
}

QVariantList System::iconThemes() const
{
    QVariantList out;
    QSet<QString> seen;
    const auto dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"icons"_s, QStandardPaths::LocateDirectory);
    for (const auto &d : dirs) {
        const auto themes = QDir(d).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto &t : themes) {
            const QString index = d + u'/' + t + u"/index.theme"_s;
            if (seen.contains(t) || t == u"hicolor" || !QFile::exists(index))
                continue;
            QSettings s(index, QSettings::IniFormat);
            if (s.value(u"Icon Theme/Directories"_s).isNull() || s.value(u"Icon Theme/Hidden"_s).toBool())
                continue;
            seen << t;
            out << QVariantMap{{u"id"_s, t}, {u"name"_s, s.value(u"Icon Theme/Name"_s, t).toString()}};
        }
    }
    return out;
}

QStringList System::lockScreens() const
{
    QStringList out;
    const QDir d(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/bismuth/lockscreens"_s);
    const auto all = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &n : all)
        if (d.exists(n + u"/main.qml"_s))
            out << n;
    return out;
}

void System::testLockScreen()
{
    for (const auto &p : {u"/usr/lib/kscreenlocker_greet"_s, u"/usr/libexec/kscreenlocker_greet"_s, QStringLiteral(BISMUTH_LIBDIR "/libexec/kscreenlocker_greet"), QStringLiteral(BISMUTH_LIBEXEC "/kscreenlocker_greet")})
        if (QFile::exists(p)) {
            QProcess::startDetached(p, {u"--testing"_s, u"--shell"_s, u"org.bismuth.shell"_s});
            return;
        }
}

// ---- what KDE's services tell the desktop --------------------------------------------------------------------------
static QString speaker(int p) { return p <= 0 ? u"audio-volume-muted"_s : p < 34 ? u"audio-volume-low"_s : p < 67 ? u"audio-volume-medium"_s : u"audio-volume-high"_s; }
void OsdService::brightnessChanged(int p) { Q_EMIT s->osd(u"brightness"_s, u"video-display-brightness"_s, p, {}); }
void OsdService::screenBrightnessChanged(int p, const QString &, const QString &label, int) { Q_EMIT s->osd(u"brightness"_s, u"video-display-brightness"_s, p, label); }
void OsdService::keyboardBrightnessChanged(int p) { Q_EMIT s->osd(u"keyboard"_s, u"input-keyboard-brightness"_s, p, {}); }
void OsdService::volumeChanged(int p) { Q_EMIT s->osd(u"volume"_s, speaker(p), p, {}); }
void OsdService::volumeChanged(int p, int) { volumeChanged(p); }
void OsdService::microphoneVolumeChanged(int p) { Q_EMIT s->osd(u"mic"_s, p > 0 ? u"microphone-sensitivity-high"_s : u"microphone-sensitivity-muted"_s, p, {}); }
void OsdService::mediaPlayerVolumeChanged(int p, const QString &player, const QString &icon) { Q_EMIT s->osd(u"volume"_s, icon, p, player); }
void OsdService::kbdLayoutChanged(const QString &l) { Q_EMIT s->osd(u"text"_s, u"input-keyboard"_s, -1, l); }
void OsdService::virtualDesktopChanged(const QString &) { }   // the popup follows workspaces itself
void OsdService::touchpadEnabledChanged(bool on) { Q_EMIT s->osd(u"text"_s, on ? u"input-touchpad-on"_s : u"input-touchpad-off"_s, -1, on ? tr("Touchpad on") : tr("Touchpad off")); }
void OsdService::wifiEnabledChanged(bool on) { Q_EMIT s->osd(u"text"_s, on ? u"network-wireless-on"_s : u"network-wireless-off"_s, -1, on ? tr("Wi-Fi on") : tr("Wi-Fi off")); }
void OsdService::bluetoothEnabledChanged(bool on) { Q_EMIT s->osd(u"text"_s, u"preferences-system-bluetooth"_s, -1, on ? tr("Bluetooth on") : tr("Bluetooth off")); }
void OsdService::wwanEnabledChanged(bool on) { Q_EMIT s->osd(u"text"_s, u"network-mobile-on"_s, -1, on ? tr("Mobile internet on") : tr("Mobile internet off")); }
void OsdService::virtualKeyboardEnabledChanged(bool on) { Q_EMIT s->osd(u"text"_s, u"input-keyboard-virtual"_s, -1, on ? tr("On-screen keyboard on") : tr("On-screen keyboard off")); }
void OsdService::powerManagementInhibitedChanged(bool on) { Q_EMIT s->osd(u"text"_s, on ? u"speedometer"_s : u"dialog-ok"_s, -1, on ? tr("Staying awake") : tr("Can sleep again")); }
void OsdService::powerProfileChanged(const QString &p) { Q_EMIT s->osd(u"text"_s, u"speedometer"_s, -1, p == u"performance" ? tr("Performance") : p == u"power-saver" ? tr("Power saver") : tr("Balanced")); }
void OsdService::showText(const QString &icon, const QString &text) { Q_EMIT s->osd(u"text"_s, icon, -1, text); }

QString System::dataFolder() const { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation); }

void System::notify(const QString &title, const QString &body, const QString &icon)
{
    call(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s, u"Notify"_s,
         {u"Bismuth"_s, uint(0), icon, title, body, QStringList(), QVariantMap(), -1});
}

void System::trash(const QList<QUrl> &files)
{
    KIO::trash(files);
}

QUrl System::desktopFolder() const { return QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)); }

QStringList System::ownWidgets() const
{
    QStringList out;
    const auto files = QDir(dataFolder() + u"/bismuth/widgets"_s).entryInfoList({u"*.qml"_s}, QDir::Files);
    for (const auto &f : files)
        out << f.completeBaseName();
    return out;
}

QStringList System::notes() const
{
    QStringList out;
    QFile f(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + u"/Notes.md"_s);
    if (f.open(QIODevice::ReadOnly)) {
        const auto lines = QString::fromUtf8(f.readAll()).split(u'\n');
        for (auto i = lines.size(); i-- > 0 && out.size() < 5;)
            if (lines[i].startsWith(u"- "))
                out << lines[i].mid(2);
    }
    return out;
}

QString System::iconFor(const QUrl &file) { return KIO::iconNameForUrl(file); }
