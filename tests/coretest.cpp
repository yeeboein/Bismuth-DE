// SPDX-License-Identifier: GPL-3.0-or-later
#include "config.h"
#include "kdestore.h"
#include "look.h"
#include "maths.h"
#include "procinfo.h"
#include "wallpaper.h"
#include <KConfig>
#include <KConfigGroup>
#include <QDir>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

static double contrast(const QColor &a, const QColor &b)
{
    auto lum = [](const QColor &c) {
        auto f = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * f(c.redF()) + 0.7152 * f(c.greenF()) + 0.0722 * f(c.blueF());
    };
    const double x = lum(a), y = lum(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

class CoreTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    int m_n = 0;
    QString fresh() { return m_dir.filePath(QString::number(++m_n)); }

private Q_SLOTS:
    void initTestCase()
    {
        qputenv("XDG_CACHE_HOME", m_dir.filePath(u"cache"_s).toLocal8Bit());   // never touch the real one
        qputenv("XDG_CONFIG_HOME", m_dir.filePath(u"config"_s).toLocal8Bit());
    }

    void everyDefaultFitsItsOwnSetting()
    {
        Config c(fresh());
        for (const auto &v : c.schema()) {
            const auto e = v.toMap();
            const QString key = e[u"key"_s].toString();
            QVERIFY2(c.clean(key, c.defaultOf(key)).isValid(), qPrintable(key));
        }
    }

    void undoAndRedo()
    {
        Config c(fresh());
        const auto before = c.value(u"dockSize"_s);
        QVERIFY(c.set(u"dockSize"_s, 60));
        QVERIFY(c.set(u"dockZoom"_s, 20));
        QVERIFY(c.undo());
        QVERIFY(c.undo());
        QCOMPARE(c.value(u"dockSize"_s), before);
        QVERIFY(c.redo());
        QCOMPARE(c.value(u"dockSize"_s).toInt(), 60);
    }

    void settingsSurviveARestart()
    {
        const QString dir = fresh();
        {
            Config c(dir);
            QVERIFY(c.set(u"accent"_s, u"#e0a458"_s));
        }
        Config again(dir);
        QCOMPARE(again.value(u"accent"_s).toString(), u"#e0a458"_s);
        QVERIFY(again.undo());
        QCOMPARE(again.value(u"accent"_s), again.defaultOf(u"accent"_s));
    }

    void nonsenseIsRefused()
    {
        Config c(fresh());
        QVERIFY(!c.set(u"accent"_s, u"not a colour"_s));
        QVERIFY(!c.set(u"noSuchSetting"_s, 1));
        QVERIFY(!c.set(u"scheme"_s, u"purple"_s));
    }

    void lookCodeRoundTrip()
    {
        Config a(fresh()), b(fresh());
        Look la(&a), lb(&b);
        QVERIFY(a.set(u"accent"_s, u"#e0567a"_s));
        QVERIFY(a.set(u"cornerRadius"_s, 8));
        QVERIFY(a.set(u"scheme"_s, u"light"_s));
        const QString code = la.code();
        QVERIFY(code.size() < 40);
        QVERIFY(lb.useCode(code.toLower()));
        QCOMPARE(b.value(u"accent"_s).toString(), u"#e0567a"_s);
        QCOMPARE(b.value(u"cornerRadius"_s).toInt(), 8);
        QCOMPARE(b.value(u"scheme"_s).toString(), u"light"_s);
        QCOMPARE(lb.code(), code);
        QVERIFY(b.undo());   // a whole look is one change
        QCOMPARE(b.value(u"scheme"_s), b.defaultOf(u"scheme"_s));
    }

    // The code has a fixed number of bits for each setting: the largest values must still fit.
    void lookCodeHoldsTheExtremes()
    {
        Config a(fresh()), b(fresh());
        Look la(&a), lb(&b);
        const auto keys = la.decode(la.code()).keys();
        for (const char *end : {"max", "min"}) {
            for (const auto &key : keys) {
                const auto e = a.entry(key);
                if (e[u"type"_s] == u"int"_s)
                    QVERIFY(a.set(key, e[QLatin1StringView(end)]));
                else if (e[u"type"_s] == u"choice"_s)
                    QVERIFY(a.set(key, end == QLatin1StringView("max") ? e[u"options"_s].toStringList().last() : e[u"options"_s].toStringList().first()));
            }
            QVERIFY(lb.useCode(la.code()));
            for (const auto &key : keys)
                QCOMPARE(b.value(key), a.value(key));
        }
    }

    void lookCodesFromTheFirstVersion()
    {
        Config c(fresh());
        Look look(&c);
        const auto v = look.decode(u"BI-3W4A-9C5C-G430-CC58-0GH2-R52"_s);
        QVERIFY(!v.isEmpty());
        QCOMPARE(v[u"accent"_s].toString(), u"#f08a4b"_s);
        QCOMPARE(v[u"cornerRadius"_s].toInt(), 10);
        QCOMPARE(v[u"titleHeight"_s].toInt(), 34);
        for (const auto &key : v.keys())
            QVERIFY2(!key.isEmpty() && !c.entry(key).isEmpty(), qPrintable(key));
    }

    // Settings that live in KDE's files: written there, read back, undone there.
    void kdesOwnSettings()
    {
        const auto inFile = [](const char *group, const char *key) { return KConfigGroup(new KConfig(u"kwinrc"_s, KConfig::SimpleConfig), QLatin1StringView(group)).readEntry(key, QString()); };
        const QString dir = fresh();
        Config c(dir);
        QCOMPARE(c.value(u"focusPolicy"_s).toString(), u"ClickToFocus"_s);
        QVERIFY(c.set(u"focusPolicy"_s, u"FocusFollowsMouse"_s));
        QCOMPARE(inFile("Windows", "FocusPolicy"), u"FocusFollowsMouse"_s);
        QVERIFY(c.isChanged(u"focusPolicy"_s));
        QVERIFY(c.set(u"edgeCorner"_s, 40));
        QCOMPARE(inFile("Windows", "ElectricBorderCornerRatio"), u"0.4"_s);
        QCOMPARE(c.value(u"edgeCorner"_s).toInt(), 40);
        QVERIFY(c.undo());
        QVERIFY(c.undo());
        QCOMPARE(inFile("Windows", "FocusPolicy"), QString());
        QCOMPARE(c.value(u"focusPolicy"_s).toString(), u"ClickToFocus"_s);
        // Somebody changes it in System Settings
        KConfig k(u"kwinrc"_s, KConfig::SimpleConfig);
        KConfigGroup(&k, u"Windows"_s).writeEntry("ClickRaise", false);
        k.sync();
        c.reload();
        QCOMPARE(c.value(u"clickRaise"_s).toBool(), false);
    }

    void whatAnOperatingSystemAdds()
    {
        const QString dir = fresh();
        QDir().mkpath(dir);
        const auto readFile = [](const QString &name) { QFile f(name); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); };
        const auto put = [&](const QString &name, const QByteArray &text) { QFile f(dir + u'/' + name); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(text); };
        put(u"10-os.json"_s, readFile(QStringLiteral(TEST_DATA "/an-operating-system.json")).replace("DIR", dir.toUtf8()));
        put(u"20-broken.json"_s, "{ not json");
        qputenv("BISMUTH_DISTRO_DIRS", dir.toLocal8Bit());
        Config c(fresh());
        qunsetenv("BISMUTH_DISTRO_DIRS");
        QCOMPARE(c.value(u"accent"_s).toString(), u"#112233"_s);
        QVERIFY(!c.isChanged(u"accent"_s));
        QCOMPARE(c.value(u"dockSize"_s), Config(fresh()).value(u"dockSize"_s));   // a silly default is ignored
        QCOMPARE(c.settingsApp(), (QStringList{u"test-settings"_s, u"--now"_s}));
        QVERIFY(!c.set(u"dockPosition"_s, u"left"_s));
        QVERIFY(c.setMany({{u"dockPosition"_s, u"left"_s}, {u"dockZoom"_s, 10}}, u"look"_s));   // a look keeps the rest
        QCOMPARE(c.value(u"dockPosition"_s).toString(), u"bottom"_s);
        QCOMPARE(c.value(u"dockZoom"_s).toInt(), 10);
        for (const auto &found : c.search(u"weather"_s))
            QVERIFY(found.toMap()[u"key"_s] != u"weather"_s);
        QCOMPARE(c.search(u"update by itself"_s).size(), 1);
        QCOMPARE(c.distro()[u"looks"_s].toList().size(), 1);
        QCOMPARE(c.distro()[u"about"_s].toMap()[u"name"_s].toString(), u"Test OS"_s);
        QCOMPARE(c.distro()[u"pages"_s].toList().first().toMap()[u"actions"_s].toList().first().toMap()[u"command"_s].toStringList(), (QStringList{u"test-update"_s, u"--check"_s}));
        QCOMPARE(c.value(u"testos.channel"_s).toString(), u"stable"_s);
        QVERIFY(!c.set(u"testos.channel"_s, u"never"_s));
        QVERIFY(c.set(u"testos.days"_s, 99));   // held to its limits
        QCOMPARE(KConfigGroup(new KConfig(u"testosrc"_s, KConfig::SimpleConfig), u"Updates"_s).readEntry("Days", 0), 30);
        QVERIFY(c.set(u"testos.auto"_s, true));
        QTRY_VERIFY(QFile::exists(dir + u"/said"_s));
        QFile said(dir + u"/said"_s);
        QTRY_VERIFY(said.isOpen() ? said.seek(0) && said.size() > 0 : said.open(QIODevice::ReadOnly) && said.size() > 0);
        QCOMPARE(said.readAll().trimmed(), "true");
        QVERIFY(c.entry(u"x"_s).isEmpty());
    }

    // The settings app and the shell change different things at almost the same moment.
    void twoProgramsAtOnce()
    {
        const QString dir = fresh();
        Config a(dir), b(dir);
        QVERIFY(a.set(u"accent"_s, u"#c2553d"_s));
        QVERIFY(b.set(u"dockZoom"_s, 20));   // hasn't heard of the first change yet
        QVERIFY(a.set(u"cornerRadius"_s, 4));
        b.reset(u"accent"_s);
        QVERIFY(a.set(u"dockGap"_s, 0));
        Config c(dir);
        QCOMPARE(c.value(u"accent"_s), c.defaultOf(u"accent"_s));
        QCOMPARE(c.value(u"dockZoom"_s).toInt(), 20);
        QCOMPARE(c.value(u"cornerRadius"_s).toInt(), 4);
        QCOMPARE(c.value(u"dockGap"_s).toInt(), 0);
        QVERIFY(b.undo());   // the last change, whoever made it
        QCOMPARE(b.value(u"dockGap"_s), b.defaultOf(u"dockGap"_s));
        QCOMPARE(b.value(u"cornerRadius"_s).toInt(), 4);
    }

    void eachColourCanBeChosen()
    {
        Config c(fresh());
        Look look(&c);
        const QColor before = look.color(u"raised"_s);
        QVERIFY(c.set(u"colorRaised"_s, u"#123456"_s));
        QCOMPARE(look.color(u"raised"_s), QColor(u"#123456"_s));
        QVERIFY(c.set(u"colorRaised"_s, u""_s));
        QCOMPARE(look.color(u"raised"_s), before);
        // A light background of one's own: the accent text has to follow it.
        QVERIFY(c.set(u"colorBg"_s, u"#ffffff"_s));
        QVERIFY(contrast(look.color(u"accentText"_s), QColor(Qt::white)) >= 4.5);
    }

    void layoutsBringTheirTheme()
    {
        Config c(fresh());
        Look look(&c);
        QVERIFY(look.ownTheme() && look.ownFrames() && !look.kdeLayout());
        QVERIFY(c.setMany(look.layoutSettings(u"kde"_s), u"KDE"_s));
        QVERIFY(look.kdeLayout() && !look.ownTheme() && !look.ownFrames());
        QCOMPARE(c.value(u"lockStyle"_s).toString(), u"kde"_s);
        QVERIFY(c.set(u"frames"_s, u"bismuth"_s));   // KDE's desktop with Bismuth's borders
        QVERIFY(look.ownFrames() && !look.ownTheme());
        QVERIFY(c.setMany(look.layoutSettings(u"dock"_s), u"Dock"_s));
        QCOMPARE(c.value(u"lockStyle"_s), c.defaultOf(u"lockStyle"_s));
    }

    void mistypedLookCode()
    {
        Config c(fresh());
        Look l(&c);
        QString code = l.code();
        const auto last = code.size() - 1;
        code[last] = code[last] == u'2' ? u'3' : u'2';
        QVERIFY(l.decode(code).isEmpty());
        QVERIFY(l.decode(u"BI-hello"_s).isEmpty());
        QVERIFY(l.decode({}).isEmpty());
    }

    void textIsReadableInAnyAccent()
    {
        for (int hue = 0; hue < 360; hue += 15)
            for (double light : {0.2, 0.45, 0.8})
                for (bool dark : {true, false}) {
                    const auto p = Look::palette(QColor::fromHslF(hue / 360.0, 0.7, light), dark);
                    auto c = [&](const char *n) { return p[QLatin1StringView(n)].value<QColor>(); };
                    const QByteArray where = QByteArray::number(hue) + (dark ? " dark " : " light ") + QByteArray::number(light);
                    QVERIFY2(contrast(c("text"), c("bg")) >= 7, where);
                    QVERIFY2(contrast(c("soft"), c("bg")) >= 4.5, where);
                    QVERIFY2(contrast(c("accentText"), c("bg")) >= 4.5, where);
                    QVERIFY2(contrast(c("onAccent"), c("accent")) >= 4.5, where);
                }
    }

    void sums_data()
    {
        QTest::addColumn<QString>("in");
        QTest::addColumn<QString>("out");
        QTest::newRow("plain") << u"12*7.5+3"_s << u"93"_s;
        QTest::newRow("brackets") << u"(1+2)*3"_s << u"9"_s;
        QTest::newRow("word") << u"firefox"_s << QString();
        QTest::newRow("divide by zero") << u"1/0"_s << QString();
        QTest::newRow("unfinished") << u"3+"_s << QString();
    }
    void sums()
    {
        QFETCH(QString, in);
        QFETCH(QString, out);
        const QString got = Maths::calc(in);
        if (out.isEmpty())
            QVERIFY2(got.isEmpty(), qPrintable(got));
        else
            QVERIFY2(got.endsWith(out), qPrintable(got));
    }
    void units() { QVERIFY(Maths::convert(u"10 km in miles"_s).contains(u"6.21"_s)); }

    void onlyServersStartAgain_data()
    {
        QTest::addColumn<QString>("line");
        QTest::addColumn<bool>("yes");
        for (const auto *l : {"npm run dev", "pnpm dev", "vite", "python3 -m http.server 5173", "/usr/bin/python3 -m http.server", "cargo run", "nvim src/main.rs"})
            QTest::newRow(l) << QString::fromLatin1(l) << true;
        for (const auto *l : {"rm -rf build", "sudo pacman -Syu", "ssh example.org", "npm publish", "git push", "bash deploy.sh", "make install"})
            QTest::newRow(l) << QString::fromLatin1(l) << false;
    }
    void onlyServersStartAgain()
    {
        QFETCH(QString, line);
        QFETCH(bool, yes);
        QCOMPARE(ProcInfo::isServer(line.split(u' ')), yes);
    }

    void wallpapersDraw()
    {
        for (const auto &style : {u"crystal"_s, u"terraces"_s}) {
            const QImage a = Wallpaper::render(style, QColor(u"#3fb8a9"_s), true, {320, 180});
            QCOMPARE(a.size(), QSize(320, 180));
            QCOMPARE(a, Wallpaper::render(style, QColor(u"#3fb8a9"_s), true, {320, 180}));   // same accent, same picture
            QVERIFY(a != Wallpaper::render(style, QColor(u"#e0567a"_s), true, {320, 180}));
        }
    }
};
QTEST_MAIN(CoreTest)
#include "coretest.moc"
