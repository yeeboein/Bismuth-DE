// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher.h"
#include "bismuth.h"
#include "config.h"
#include <KIO/ApplicationLauncherJob>
#include <KIO/CommandLauncherJob>
#include <KIO/OpenUrlJob>
#include <KService>
#include <KServiceAction>
#include <KShell>
#include <KTerminalLauncherJob>
#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

using namespace Qt::StringLiterals;

static KService::Ptr find(const QString &id)
{
    if (id.startsWith(u'/'))
        return KService::Ptr(new KService(id));
    auto s = KService::serviceByStorageId(id);
    return s ? s : KService::serviceByDesktopName(QString(id).remove(u".desktop"_s));
}

bool Launcher::app(const QString &id, const QStringList &urls, const QString &dir)
{
    const auto s = find(id);
    if (!s || !s->isValid())
        return false;
    if (!dir.isEmpty()) {
        // ApplicationLauncherJob has no working folder of its own.
        KService::Ptr copy(new KService(*s));
        copy->setWorkingDirectory(dir);
        auto *job = new KIO::ApplicationLauncherJob(copy);
        job->setUrls(QUrl::fromStringList(urls));
        job->start();
        return true;
    }
    auto *job = new KIO::ApplicationLauncherJob(s);
    job->setUrls(QUrl::fromStringList(urls));
    job->start();
    return true;
}

void Launcher::action(const QString &id, const QString &action)
{
    const auto s = find(id);
    if (!s)
        return;
    const auto actions = s->actions();
    for (const auto &a : actions)
        if (a.name() == action)
            (new KIO::ApplicationLauncherJob(a))->start();
}

void Launcher::open(const QString &target)
{
    auto *job = new KIO::OpenUrlJob(QUrl::fromUserInput(KShell::tildeExpand(target), QDir::homePath(), QUrl::AssumeLocalFile));
    job->setRunExecutables(false);
    job->start();
}

void Launcher::run(const QStringList &command, const QString &dir)
{
    if (command.isEmpty())
        return;
    auto *job = new KIO::CommandLauncherJob(command.first(), command.mid(1));
    job->setWorkingDirectory(dir.isEmpty() ? QDir::homePath() : dir);
    job->start();
}

void Launcher::terminal(const QString &line, const QString &dir)
{
    auto *job = new KTerminalLauncherJob(line.isEmpty() ? QString() : u"bash -c "_s + KShell::quoteArg(line + u"\nexec \"${SHELL:-bash}\""_s));
    job->setWorkingDirectory(dir.isEmpty() ? QDir::homePath() : dir);
    job->start();
}

void Launcher::copy(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

QVariantMap Launcher::info(const QString &id)
{
    const auto s = find(id);
    if (!s || !s->isValid())
        return {};
    QVariantList actions;
    const auto all = s->actions();
    for (const auto &a : all)
        if (!a.noDisplay() && !a.isSeparator())
            actions << QVariantMap{{u"id"_s, a.name()}, {u"name"_s, a.text()}, {u"icon"_s, a.icon()}};
    return {{u"name"_s, s->name()}, {u"icon"_s, s->icon()}, {u"comment"_s, s->comment()}, {u"id"_s, s->storageId()}, {u"actions"_s, actions}};
}

void Launcher::settings(const QString &page)
{
    // An operating system may bring a settings app of its own.
    QStringList app = Bismuth::config()->settingsApp();
    if (app.isEmpty() || QStandardPaths::findExecutable(app.first()).isEmpty())
        app = QStringList{u"bismuth-settings"_s};
    run(page.isEmpty() ? app : app + QStringList{page});
}

void Launcher::kdeSettings(const QString &module)
{
    run(module.isEmpty() ? QStringList{u"systemsettings"_s} : QStringList{u"systemsettings"_s, module});
}
