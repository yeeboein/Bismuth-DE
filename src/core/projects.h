// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusContext>
#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QVariantList>
class Config;

// Project workspaces. A project is a folder, a workspace named after it, and the windows that belong there.
// Each is one JSON file in ~/.config/bismuth/projects:
//   { name, dir, tiling, windows: [{ app, kind, args, dir, command, allowed, urls, rect: [x, y, w, h], maximized }] }
// rect is in fractions of the screen, so a project opens properly on another monitor.
//
// KWin does the window work. The bismuth-projects KWin script asks claim() where each new window goes; reading the
// current windows is a short script handed to KWin, which answers through report().
class Projects : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bismuth.Projects")
    Q_PROPERTY(QString current READ current NOTIFY changed)
public:
    explicit Projects(Config *config, QObject *parent = nullptr);

    // Opened most recently first. Folders in the projects folder that were never opened come last.
    Q_INVOKABLE QVariantList list() const;
    Q_INVOKABLE QVariantMap get(const QString &id) const;
    Q_INVOKABLE void update(const QString &id, const QVariantMap &project);
    Q_INVOKABLE void remove(const QString &id);   // forgets the layout; never touches the folder
    Q_INVOKABLE void create(const QString &name, const QString &kind);
    Q_INVOKABLE void clone(const QString &ownerRepo);
    Q_INVOKABLE static QStringList serverCommands(const QString &dir);   // guesses for a folder never opened before
    QString current() const { return m_current; }

    static QJsonObject windowFor(const QJsonObject &kwinWindow, const QString &projectDir);

public Q_SLOTS:   // also on D-Bus
    void open(const QString &id);
    void save(const QString &name);    // the workspace you are in
    void close(const QString &id);
    // From KWin
    QString claim(const QString &app, int pid);
    void report(const QString &what, const QString &json);

Q_SIGNALS:
    void changed();
    void message(const QString &text);

private:
    QString file(const QString &id) const;
    QJsonObject read(const QString &id) const;
    void write(const QString &id, const QJsonObject &project);
    void kwin(const QString &script);
    void launch(const QString &id, const QString &desktop);
    void start(const QJsonObject &window, const QJsonObject &project);
    QString folder() const;
    static QString preferredEditor();
    static QString idFor(const QString &name);

    struct Expected {
        QJsonObject window;
        QString desktop;
        QDateTime until;
        QStringList command;   // how it was started, to tell two terminals apart
    };
    Config *m_config;
    QList<Expected> m_expected;
    QHash<QString, QString> m_open;       // project -> workspace id
    QHash<QString, QDateTime> m_opened;
    QString m_current;
};
