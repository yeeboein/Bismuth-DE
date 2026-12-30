// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusContext>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
class Config;
class QSocketNotifier;

// The bits of the machine the shell shows, plus the messages KDE's services send to "the desktop".
class System : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_PROPERTY(QStringList cameraUsers READ cameraUsers NOTIFY cameraChanged)
    Q_PROPERTY(bool watchStats READ watchStats WRITE setWatchStats NOTIFY statsChanged)
    Q_PROPERTY(double cpu READ cpu NOTIFY statsChanged)
    Q_PROPERTY(double memory READ memory NOTIFY statsChanged)
    Q_PROPERTY(QString memoryText READ memoryText NOTIFY statsChanged)
    Q_PROPERTY(QStringList tiledDesktops READ tiledDesktops NOTIFY tilingChanged)
    Q_PROPERTY(QVariantMap badges READ badges NOTIFY badgesChanged)   // app -> { count, progress, urgent }
    Q_PROPERTY(bool trashFull READ trashFull NOTIFY trashChanged)
    Q_PROPERTY(QString userName READ userName CONSTANT)
    Q_PROPERTY(QString userPicture READ userPicture CONSTANT)
    Q_PROPERTY(QString dataFolder READ dataFolder CONSTANT)
    Q_PROPERTY(QUrl desktopFolder READ desktopFolder CONSTANT)
    Q_PROPERTY(QStringList ownWidgets READ ownWidgets CONSTANT)
    Q_PROPERTY(QStringList notes READ notes NOTIFY notesChanged)
public:
    explicit System(Config *config, QObject *parent = nullptr);
    QStringList cameraUsers() const { return m_camera; }
    bool watchStats() const { return m_stats.isActive(); }
    void setWatchStats(bool on);
    double cpu() const { return m_cpu; }
    double memory() const { return m_memory; }
    QString memoryText() const;
    QStringList tiledDesktops() const { return m_tiled; }
    QVariantMap badges() const { return m_badges; }
    bool trashFull() const { return m_trash; }
    QString userName() const;
    QString userPicture() const;
    QString dataFolder() const;
    QUrl desktopFolder() const;
    QStringList ownWidgets() const;
    QStringList notes() const;
    Q_INVOKABLE static QString iconFor(const QUrl &file);

    Q_INVOKABLE void emptyTrash();
    Q_INVOKABLE void trash(const QList<QUrl> &files);
    Q_INVOKABLE void toggleTiling();
    Q_INVOKABLE void invokeKWin(const QString &shortcut);
    Q_INVOKABLE void setDesktop(const QString &id);
    Q_INVOKABLE void lock();
    Q_INVOKABLE void leave(const QString &how);   // logout, shutdown, reboot, suspend
    Q_INVOKABLE void setBluetooth(bool on);
    Q_INVOKABLE QStringList fonts(bool mono) const;
    Q_INVOKABLE QVariantList iconThemes() const;
    Q_INVOKABLE QVariantList cursorThemes() const;
    Q_INVOKABLE static QUrl locate(const QString &inDataFolders);   // a file in /usr/share or the like
    Q_INVOKABLE QStringList lockScreens() const;
    Q_INVOKABLE void testLockScreen();
    Q_INVOKABLE void notify(const QString &title, const QString &body, const QString &icon);

public Q_SLOTS:   // org.bismuth.Shell on D-Bus, from the tiling script
    void tilingState(const QString &desktop, bool on);
    QString tilingDesktops() const { return m_tiled.join(u','); }

Q_SIGNALS:
    void cameraChanged();
    void statsChanged();
    void tilingChanged();
    void badgesChanged();
    void trashChanged();
    void notesChanged();
    // For the popup. percent is -1 when there is only text.
    void osd(const QString &kind, const QString &icon, int percent, const QString &text);

private Q_SLOTS:
    void launcherEntry(const QString &uri, const QVariantMap &properties);

private:
    void watchCamera();
    void findCameraUsers();
    void readStats();
    void checkTrash();
    Config *m_config;
    QStringList m_camera, m_tiled;
    QTimer m_stats, m_cameraSoon;
    double m_cpu = 0, m_memory = 0;
    qint64 m_used = 0, m_total = 0, m_lastIdle = 0, m_lastAll = 0;
    QVariantMap m_badges;
    bool m_trash = false;
    int m_inotify = -1;
};

// KDE's services report volume, brightness and such to org.kde.plasmashell. In a Bismuth session that is us.
class OsdService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.osdService")
public:
    explicit OsdService(System *system)
        : QObject(system)
        , s(system)
    {
    }
public Q_SLOTS:
    void brightnessChanged(int percent);
    void screenBrightnessChanged(int percent, const QString &display, const QString &label, int position);
    void keyboardBrightnessChanged(int percent);
    void volumeChanged(int percent);
    void volumeChanged(int percent, int maximum);
    void microphoneVolumeChanged(int percent);
    void mediaPlayerVolumeChanged(int percent, const QString &player, const QString &icon);
    void kbdLayoutChanged(const QString &layout);
    void virtualDesktopChanged(const QString &name);
    void touchpadEnabledChanged(bool on);
    void wifiEnabledChanged(bool on);
    void bluetoothEnabledChanged(bool on);
    void wwanEnabledChanged(bool on);
    void virtualKeyboardEnabledChanged(bool on);
    void powerManagementInhibitedChanged(bool on);
    void powerProfileChanged(const QString &profile);
    void showText(const QString &icon, const QString &text);

private:
    System *s;
};
