// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "distro.h"
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonObject>
#include <QLockFile>
#include <QQmlPropertyMap>
#include <QTimer>

#include <memory>

// Every setting in Bismuth. data/schema.json says which exist; the user's file only holds what they changed.
// QML reads settings as plain bindable properties: Config.dockSize
class Config : public QQmlPropertyMap
{
    Q_OBJECT
public:
    // kde: also the settings kept in KDE's files. The window frames run inside KWin and don't need those.
    explicit Config(const QString &dir = {}, QObject *parent = nullptr, bool kde = true);

    Q_INVOKABLE QVariantList schema() const { return m_schema.toVariantList(); }
    Q_INVOKABLE QVariantMap entry(const QString &key) const { return m_entries.value(key).toVariantMap(); }
    Q_INVOKABLE QVariant defaultOf(const QString &key) const;
    Q_INVOKABLE bool isChanged(const QString &key) const;
    Q_INVOKABLE bool isLocked(const QString &key) const { return m_distro.locked.contains(key); }   // by the system
    // What the operating system added: { about, looks, pages, hiddenPages, settingsApp }
    Q_INVOKABLE QVariantMap distro() const;
    QStringList settingsApp() const { return m_distro.settingsApp; }

    // Returns false if the key does not exist or the value makes no sense for it.
    Q_INVOKABLE bool set(const QString &key, const QVariant &value);
    Q_INVOKABLE bool setMany(const QVariantMap &values, const QString &label);
    Q_INVOKABLE void reset(const QString &key);

    // Newest first: [{ id, time, label, before, after }]
    Q_INVOKABLE QVariantList history() const;
    Q_INVOKABLE bool undo(int id = -1);   // -1: the last change
    Q_INVOKABLE bool redo();
    Q_INVOKABLE QVariantList search(const QString &text) const;

    // Turns text or a loose value into one that fits the setting; invalid QVariant if it can't.
    QVariant clean(const QString &key, const QVariant &value) const;
    QString dir() const { return m_dir; }
    void reload();

Q_SIGNALS:
    void changed(const QStringList &keys);
    void historyChanged();
    void kdeChanged();   // something was written to one of KDE's files, by anyone

protected:
    QVariant updateValue(const QString &key, const QVariant &input) override;

private:
    void readSchema();
    void apply(const QJsonObject &user, bool kdeToo);
    void watch();
    void save();
    void loadHistory();
    void saveHistory();
    void write(const QJsonObject &values);   // null value: back to default
    QString file() const { return m_dir + QStringLiteral("/bismuth.json"); }

    QString m_dir;
    QJsonArray m_schema;
    QHash<QString, QJsonObject> m_entries;
    Distro m_distro;
    bool m_kde;
    QJsonObject m_user;
    QJsonArray m_history;   // oldest first
    QJsonArray m_redo;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;

    struct Turn {
        explicit Turn(Config *);
        ~Turn();
        Config *m_c;
    };
    int m_turns = 0;
    std::unique_ptr<QLockFile> m_lock;
};
