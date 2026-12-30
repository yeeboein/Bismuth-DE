// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <KConfig>
#include <KConfigGroup>
#include <KGlobalAccel>
#include <KGlobalShortcutInfo>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QKeySequence>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

// The keys of one program, as KDE's shortcut service knows it: lent to somebody else for a while, and given back.
class Keys
{
public:
    explicit Keys(const QString &component)
        : m_state(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/bismuth/state"_s, KConfig::SimpleConfig)
        , m_component(component)
        , m_lent(&m_state, u"Lent keys "_s + component)
    {
    }
    // Takes the keys away from one action. Which: only these, or all of them.
    void lend(const QString &action, const QList<QKeySequence> &which = {})
    {
        const auto now = KGlobalAccel::self()->globalShortcut(m_component, action);
        QStringList kept, gone;
        for (const auto &k : now)
            if (!k.isEmpty())
                (which.isEmpty() || which.contains(k) ? gone : kept) << k.toString(QKeySequence::PortableText);
        if (gone.isEmpty())
            return;
        if (!m_lent.hasKey(action))
            m_lent.writeEntry(action, kept + gone);
        set(action, kept);
    }
    // Takes a key away from whatever in this component has it.
    void lendKeys(const QList<QKeySequence> &keys)
    {
        for (const auto &k : keys)
            for (const auto &info : KGlobalAccel::globalShortcutsByKey(k))
                if (info.componentUniqueName() == m_component)
                    lend(info.uniqueName(), {k});
    }
    void giveBack()
    {
        const auto all = m_lent.keyList();
        for (const auto &action : all) {
            set(action, m_lent.readEntry(action, QStringList()));
            m_lent.deleteEntry(action);
        }
    }

    // Bismuth is leaving: no key stays with it, and Plasma has its own again.
    static void handBackAll()
    {
        const auto bus = QDBusConnection::sessionBus();
        if (bus.interface() && bus.interface()->isServiceRegistered(u"org.kde.kglobalaccel"_s)) {
            auto names = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/component/bismuth"_s, u"org.kde.kglobalaccel.Component"_s, u"shortcutNames"_s);
            const QDBusReply<QStringList> ours = bus.call(names, QDBus::Block, 2000);
            for (const auto &action : ours.value()) {
                auto m = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"unregister"_s);
                m << u"bismuth"_s << action;
                bus.call(m, QDBus::Block, 2000);
            }
            Keys(u"plasmashell"_s).giveBack();
            return;
        }
        // Nobody is looking after the keys now, for example outside a desktop: change their file.
        KConfig file(u"kglobalshortcutsrc"_s, KConfig::SimpleConfig);
        file.deleteGroup(u"bismuth"_s);
        KConfigGroup plasma(&file, u"plasmashell"_s);
        Keys lent(u"plasmashell"_s);
        for (const auto &action : lent.m_lent.keyList()) {
            QStringList e = plasma.readEntry(action, QStringList());
            if (e.size() < 3)
                continue;
            e[0] = lent.m_lent.readEntry(action, QStringList()).join(u'\t');
            plasma.writeEntry(action, e);
        }
    }

private:
    void set(const QString &action, const QStringList &keys)
    {
        QList<int> codes;
        for (const auto &k : keys)
            if (const auto s = QKeySequence::fromString(k, QKeySequence::PortableText); !s.isEmpty())
                codes << s[0].toCombined();
        qDBusRegisterMetaType<QList<int>>();
        auto m = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"setForeignShortcut"_s);
        m << QStringList{m_component, action, m_component, action} << QVariant::fromValue(codes);
        QDBusConnection::sessionBus().call(m, QDBus::Block, 2000);
    }
    KConfig m_state;
    QString m_component;
    KConfigGroup m_lent;
};
