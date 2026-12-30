// SPDX-License-Identifier: GPL-3.0-or-later
// bismuth-ctl: everything the settings app can do, from a terminal or a keyboard shortcut.
#include "applier.h"
#include "bismuth.h"
#include "config.h"
#include "look.h"
#include "wallpaper.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QTextStream>

using namespace Qt::StringLiterals;

static int help()
{
    QTextStream(stdout) << R"(bismuth-ctl: control Bismuth

  list [WORDS]             every setting (or the ones about WORDS) and its value
  get KEY                  one setting
  set KEY VALUE            change it, like: set accent '#e0a458'
  reset KEY                back to the default
  undo, redo               the last change
  history                  what was changed

  look                     your look as a code to share
  look CODE                use somebody else's

  open NAME                spotlight, control, calendar, dock, projects, widgets
  do ACTION                'layout kde', 'layout dock', lock, tiling, 'focus on', 'timer 5', 'wifi off'...
  project open|save|close NAME

  restore-kde              put back the KDE settings from before Bismuth
)";
    return 0;
}

static QString show(const QVariant &v)
{
    if (v.metaType() == QMetaType::fromType<QString>() || v.typeId() == QMetaType::Int || v.typeId() == QMetaType::Bool)
        return v.toString();
    return QString::fromUtf8(QJsonDocument::fromVariant(v).toJson(QJsonDocument::Compact));
}

static int shell(const QString &path, const QString &interface, const QString &method, const QString &arg)
{
    auto m = QDBusMessage::createMethodCall(u"org.bismuth.Shell"_s, path, interface, method);
    m << arg;
    const auto r = QDBusConnection::sessionBus().call(m, QDBus::Block, 3000);
    if (r.type() != QDBusMessage::ErrorMessage)
        return 0;
    QTextStream(stderr) << "Bismuth's shell isn't running: " << r.errorMessage() << '\n';
    return 1;
}

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");   // colours and fonts, no window
    QGuiApplication app(argc, argv);
    const QStringList a = app.arguments().mid(1);
    const QString cmd = a.value(0);
    QTextStream out(stdout), err(stderr);
    if (cmd.isEmpty() || cmd == u"help" || cmd == u"--help" || cmd == u"-h")
        return help();
    if (cmd == u"open")
        return shell(u"/Shell"_s, u"org.bismuth.Shell"_s, u"open"_s, a.value(1));
    if (cmd == u"do")
        return shell(u"/Shell"_s, u"org.bismuth.Shell"_s, u"action"_s, a.mid(1).join(u' '));
    if (cmd == u"project" && a.size() >= 2 && QStringList{u"open"_s, u"save"_s, u"close"_s}.contains(a[1]))
        return shell(u"/Projects"_s, u"org.bismuth.Projects"_s, a[1], a.mid(2).join(u' '));

    auto *config = Bismuth::config();
    const auto known = [&](const QString &key) {
        if (!config->entry(key).isEmpty())
            return true;
        err << "There is no setting called '" << key << "'. Try: bismuth-ctl list " << key << '\n';
        return false;
    };
    if (cmd == u"list") {
        const auto entries = a.size() > 1 ? config->search(a.mid(1).join(u' ')) : config->schema();
        for (const auto &v : entries) {
            const auto e = v.toMap();
            const QString key = e[u"key"_s].toString();
            out << (config->isChanged(key) ? "* " : "  ") << key.leftJustified(20) << ' ' << show(config->value(key)).leftJustified(18) << ' ' << e[u"label"_s].toString() << '\n';
        }
        return 0;
    }
    if (cmd == u"get" && a.size() == 2) {
        if (!known(a[1]))
            return 1;
        out << show(config->value(a[1])) << '\n';
        return 0;
    }
    if (cmd == u"set" && a.size() == 3) {
        if (!known(a[1]))
            return 1;
        if (config->set(a[1], a[2]))
            return 0;
        const auto e = config->entry(a[1]);
        err << "That doesn't fit " << a[1];
        if (e.contains(u"options"_s))
            err << ". Use one of: " << e[u"options"_s].toStringList().join(u", "_s);
        err << '\n';
        return 1;
    }
    if (cmd == u"reset" && a.size() == 2) {
        if (!known(a[1]))
            return 1;
        config->reset(a[1]);
        return 0;
    }
    if (cmd == u"undo" || cmd == u"redo") {
        if (cmd == u"undo" ? config->undo() : config->redo())
            return 0;
        err << "Nothing to " << cmd << '\n';
        return 1;
    }
    if (cmd == u"history") {
        const auto all = config->history();
        for (const auto &h : all)
            out << QDateTime::fromMSecsSinceEpoch(h.toMap()[u"time"_s].toLongLong()).toString(u"yyyy-MM-dd HH:mm"_s) << "  " << h.toMap()[u"label"_s].toString() << '\n';
        return 0;
    }
    if (cmd == u"boot-image" && a.size() == 3 && QColor::isValidColorName(a[2])) {   // for bismuth-system-look
        QFile f;
        return f.open(stdout, QIODevice::WriteOnly) && Wallpaper::bootStep(a[1].toInt(), QColor::fromString(a[2])).save(&f, "PNG") ? 0 : 1;
    }
    if (cmd == u"wallpaper-image" && a.size() == 4 && QColor::isValidColorName(a[2])) {   // the login screen's first picture
        QFile f;
        return f.open(stdout, QIODevice::WriteOnly) && Wallpaper::render(a[1], QColor::fromString(a[2]), a[3] != u"light", {1920, 1080}).save(&f, "PNG", 60) ? 0 : 1;
    }
    if (cmd == u"look") {
        if (a.size() == 1) {
            out << Bismuth::look()->code() << '\n';
            return 0;
        }
        if (Bismuth::look()->useCode(a.mid(1).join(QString())))
            return 0;
        err << "That code isn't right. Check for a missing or mistyped letter.\n";
        return 1;
    }
    if (cmd == u"restore-kde") {
        if (Applier::restore(config->dir())) {
            out << "Your KDE settings from before Bismuth are back. Log in to Plasma to see them.\n";
            return 0;
        }
        err << "There is no saved copy: Bismuth hasn't changed anything.\n";
        return 1;
    }
    help();
    return 1;
}
