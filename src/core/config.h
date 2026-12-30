// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlPropertyMap>
#include <QTimer>

// Every setting in Bismuth. data/schema.json says which exist; the user's file only holds what they changed.
// QML reads settings as plain bindable properties: Config.dockSize
class Config : public QQmlPropertyMap
{
    Q_OBJECT
public:
    explicit Config(const QString &dir = {}, QObject *parent = nullptr);

    Q_INVOKABLE QVariantList schema() const { return m_schema.toVariantList(); }
    Q_INVOKABLE QVariantMap entry(const QString &key) const { return m_entries.value(key).toVariantMap(); }
    Q_INVOKABLE QVariant defaultOf(const QString &key) const;
    Q_INVOKABLE bool isChanged(const QString &key) const { return m_user.contains(key); }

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

protected:
    QVariant updateValue(const QString &key, const QVariant &input) override;

private:
    void apply(const QJsonObject &user);
    void save();
    void loadHistory();
    void saveHistory();
    void write(const QJsonObject &values);   // null value: back to default
    QString file() const { return m_dir + QStringLiteral("/bismuth.json"); }

    QString m_dir;
    QJsonArray m_schema;
    QHash<QString, QJsonObject> m_entries;
    QJsonObject m_user;
    QJsonArray m_history;   // oldest first
    QJsonArray m_redo;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
};
