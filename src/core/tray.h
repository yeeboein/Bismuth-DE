// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusContext>
#include <QObject>
#include <QVariantList>

// Icons of apps running in the background (StatusNotifierItem), shown in the control centre.
class Tray : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)   // { id, title, icon, status, menu }
public:
    explicit Tray(QObject *parent = nullptr);
    QVariantList items() const { return m_items.values(); }
    Q_INVOKABLE void activate(const QString &id, bool middle = false);
    Q_INVOKABLE void openMenu(const QString &id);
    Q_INVOKABLE void clickMenu(const QString &id, int entry);

Q_SIGNALS:
    void changed();
    void menuReady(const QString &id, const QVariantList &entries);   // { id, label, icon, separator, enabled, checked, depth }

private Q_SLOTS:
    void added(const QString &service);
    void removed(const QString &service);
    void refreshSender();

private:
    void fetch(const QString &id);
    QMap<QString, QVariant> m_items;
};
