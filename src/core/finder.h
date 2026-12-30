// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonObject>
#include <QObject>
#include <QVariantList>
#include <atomic>
#include <memory>
class Config;
class Projects;

// What Spotlight finds. Ported from Devium Spotlight (GPL-3.0), which is where the words it understands come from:
//   an app, setting, file or open window     2+2*3   20% of 340   10 km in miles
//   :party   > htop   clip word   note buy milk   proj my   new python my-app   snip docker   docs python:split
//   yt cats   github.com   clone owner/repo   dark mode   lock screen keybind
//
// A result is { title, sub, icon, tag, kind, value }. kind says what activate() does with value.
class Finder : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
public:
    Finder(Config *config, Projects *projects, QObject *parent = nullptr);

    QVariantList results() const { return m_shown; }
    QString query() const { return m_query; }
    void setQuery(const QString &q);

    // Does what the result says. Returns the text to show for a moment before closing ("Copied"), or nothing.
    Q_INVOKABLE QString activate(const QVariantMap &result);
    Q_INVOKABLE QVariantList allApps() const;
    Q_INVOKABLE QVariantList recent() const;
    Q_INVOKABLE void forgetUsage();
    // Every settings module KDE has installed: { title, sub, icon, id }
    Q_INVOKABLE static QVariantList kdeModules();

Q_SIGNALS:
    void resultsChanged();
    void queryChanged();
    void noted();
    void shellAction(const QString &name);   // "lock", "wifi off"...: things the shell does itself

private:
    using Results = QVariantList;
    static QVariantMap item(const QString &title, const QString &sub, const QString &icon, const QString &tag, const QString &kind, const QVariant &value, int score = 0);
    Results special(const QString &raw, bool *handled);
    Results apps(const QString &q) const;
    Results settings(const QString &q) const;
    Results web(const QString &raw) const;
    Results emoji(const QString &words) const;
    Results notes(const QString &raw) const;
    Results templates(const QString &raw) const;
    Results projectItems(const QString &word) const;
    Results snippets(const QString &word) const;
    Results switches(const QString &q) const;
    void clipboard(const QString &word);
    void keybinds(const QString &raw, bool full);
    void windows(const QString &q);
    void files(const QString &q);
    // Results that take a moment arrive later, if the text has not changed meanwhile.
    void later(int slot, const Results &r, int serial);
    void publish();
    void remember(const QString &id);

    Config *m_config;
    Projects *m_projects;
    QString m_query;
    int m_serial = 0;
    std::shared_ptr<std::atomic_int> m_live = std::make_shared<std::atomic_int>(0);   // the file search reads it from its thread
    QMap<int, Results> m_parts;   // shown in key order
    Results m_shown;
    QJsonObject m_usage;
    mutable QList<std::tuple<QString, QString, QString>> m_emoji;
};
