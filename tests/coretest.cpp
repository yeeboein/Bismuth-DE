// SPDX-License-Identifier: GPL-3.0-or-later
#include "config.h"
#include "look.h"
#include "maths.h"
#include "procinfo.h"
#include "wallpaper.h"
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
