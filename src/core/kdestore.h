// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <KConfig>
#include <QHash>
#include <QJsonObject>
#include <QVariant>
#include <memory>

// Settings that belong to KDE stay in KDE's own files, so its System Settings and Bismuth's always agree.
// A setting's "store" says where: { file, group: [...], key, scale }. Distributions can point it at any such file.
class KdeStore
{
public:
    static bool has(const QJsonObject &entry) { return entry.contains(QLatin1StringView("store")); }
    static QString path(const QJsonObject &entry);
    QVariant read(const QJsonObject &entry);           // invalid when nobody ever set it
    bool chosen(const QJsonObject &entry) const;       // set by this person, not by the system
    static void write(const QJsonObject &entry, const QJsonValue &value);   // null takes it out
    // Tells the running desktop about it.
    static void tell(const QList<QJsonObject> &entries, const QVariantMap &values);

private:
    QHash<QString, std::shared_ptr<KConfig>> m_files;   // read once per KdeStore
};
