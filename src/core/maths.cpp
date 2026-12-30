// SPDX-License-Identifier: GPL-3.0-or-later
#include "maths.h"
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <cmath>
#include <numbers>
#include <optional>

using namespace Qt::StringLiterals;

namespace
{
// expression := term (+|- term)*   term := unary (*|/|mod unary)*   unary := -unary | power   power := atom[%!] (^ unary)?
class Parser
{
public:
    explicit Parser(const QString &s)
        : m_s(s)
    {
    }
    std::optional<double> run()
    {
        const double v = sum();
        return m_ok && m_i == m_s.size() && std::isfinite(v) ? std::optional(v) : std::nullopt;
    }

private:
    bool eat(QChar c)
    {
        if (m_i < m_s.size() && m_s[m_i] == c) {
            ++m_i;
            return true;
        }
        return false;
    }
    double fail()
    {
        m_ok = false;
        return 0;
    }
    double sum()
    {
        double v = product();
        while (m_ok) {
            const bool plus = eat(u'+');
            if (!plus && !eat(u'-'))
                break;
            m_percent = false;
            double b = product();
            if (m_percent)   // 200 + 10% means 10% of the 200
                b *= v;
            v = plus ? v + b : v - b;
        }
        m_percent = false;
        return v;
    }
    double product()
    {
        double v = unary();
        while (m_ok) {
            if (eat(u'*'))
                v *= unary();
            else if (eat(u'/'))
                v /= unary();
            else if (m_s.mid(m_i, 3) == u"mod") {
                m_i += 3;
                v = std::fmod(v, unary());
            } else
                break;
            m_percent = false;
        }
        return v;
    }
    double unary()
    {
        if (++m_depth > 200)
            return fail();
        const double v = eat(u'-') ? -unary() : eat(u'+') ? unary() : power();
        --m_depth;
        return v;
    }
    double power()
    {
        double v = atom();
        if (eat(u'!'))
            v = v >= 0 && v <= 170 && v == std::floor(v) ? std::round(std::tgamma(v + 1)) : fail();
        if (eat(u'%')) {
            v /= 100;
            m_percent = true;
        }
        return eat(u'^') ? std::pow(v, unary()) : v;
    }
    double atom()
    {
        if (eat(u'(')) {
            const double v = sum();
            return eat(u')') ? v : fail();
        }
        const auto start = m_i;
        while (m_i < m_s.size() && (m_s[m_i].isDigit() || m_s[m_i] == u'.'))
            ++m_i;
        if (m_i > start) {
            if (m_i < m_s.size() - 1 && m_s[m_i] == u'e' && m_s[m_i + 1].isDigit())
                for (++m_i; m_i < m_s.size() && m_s[m_i].isDigit(); ++m_i) { }
            bool ok;
            const double v = m_s.mid(start, m_i - start).toDouble(&ok);
            return ok ? v : fail();
        }
        while (m_i < m_s.size() && (m_s[m_i].isLetter() || (m_i > start && m_s[m_i].isDigit())))
            ++m_i;
        const QString name = m_s.mid(start, m_i - start);
        if (name == u"pi")
            return std::numbers::pi;
        if (name == u"e")
            return std::numbers::e;
        if (name == u"tau")
            return 2 * std::numbers::pi;
        using F = double (*)(double);
        static const QHash<QString, F> functions = {
            {u"sqrt"_s, std::sqrt}, {u"sin"_s, std::sin}, {u"cos"_s, std::cos}, {u"tan"_s, std::tan}, {u"asin"_s, std::asin},
            {u"acos"_s, std::acos}, {u"atan"_s, std::atan}, {u"log"_s, std::log}, {u"ln"_s, std::log}, {u"log10"_s, std::log10},
            {u"log2"_s, std::log2}, {u"exp"_s, std::exp}, {u"abs"_s, std::fabs}, {u"floor"_s, std::floor}, {u"ceil"_s, std::ceil},
            {u"round"_s, std::round},
        };
        const F f = functions.value(name);
        if (!f || !eat(u'('))
            return fail();
        const double v = sum();
        return eat(u')') ? f(v) : fail();
    }
    QString m_s;
    qsizetype m_i = 0;
    int m_depth = 0;
    bool m_ok = true, m_percent = false;
};

QString show(double v, int digits)
{
    const QLocale c = QLocale::c();
    if (std::abs(v) < 1e15 && std::abs(v - std::round(v)) < 1e-9 * std::max(1.0, std::abs(v)))
        return c.toString(qint64(std::llround(v)));
    return c.toString(v, 'g', digits);
}

struct Unit {
    int kind;   // 0 length, 1 weight, 2 volume, 3 data, 4 time, 5 speed, 6 temperature
    double factor;
};
const QHash<QString, Unit> &units()
{
    static const QHash<QString, Unit> u = [] {
        QHash<QString, Unit> h;
        auto add = [&](int kind, double f, const char *names) {
            for (const auto &n : QString::fromLatin1(names).split(u' '))
                h.insert(n, {kind, f});
        };
        add(0, 0.001, "mm"), add(0, 0.01, "cm"), add(0, 1, "m metre metres meter meters"), add(0, 1000, "km kilometres kilometers");
        add(0, 0.0254, "in inch inches"), add(0, 0.3048, "ft foot feet"), add(0, 0.9144, "yd yard yards"), add(0, 1609.344, "mi mile miles");
        add(1, 0.001, "mg"), add(1, 1, "g gram grams"), add(1, 1000, "kg kilo kilos"), add(1, 453.59237, "lb lbs pound pounds");
        add(1, 28.349523, "oz ounce ounces"), add(1, 6350.29318, "st stone"), add(1, 1e6, "tonne tonnes");
        add(2, 0.001, "ml"), add(2, 1, "l litre litres liter liters"), add(2, 3.785412, "gal gallon gallons"), add(2, 0.568261, "pint pints"), add(2, 0.24, "cup cups");
        add(3, 1, "b byte bytes"), add(3, 1e3, "kb"), add(3, 1e6, "mb"), add(3, 1e9, "gb"), add(3, 1e12, "tb");
        add(3, 1024, "kib"), add(3, 1048576, "mib"), add(3, 1073741824, "gib"), add(3, 1099511627776, "tib");
        add(4, 0.001, "ms"), add(4, 1, "s sec secs second seconds"), add(4, 60, "min mins minute minutes"), add(4, 3600, "h hr hrs hour hours");
        add(4, 86400, "day days"), add(4, 604800, "week weeks"), add(4, 31557600, "year years");
        add(5, 1 / 3.6, "kmh km/h kph"), add(5, 0.44704, "mph"), add(5, 1, "m/s"), add(5, 0.514444, "knot knots");
        add(6, 0, "c celsius"), add(6, 1, "f fahrenheit"), add(6, 2, "k kelvin");
        return h;
    }();
    return u;
}
}

QString Maths::calc(const QString &text)
{
    QString s = text.toLower().trimmed();
    // "20% of 340"
    static const QRegularExpression of(u"%\\s*of\\s+"_s), spaces(u"\\s+"_s), onlyNumber(u"^[\\d.,\\s]*$"_s), digit(u"\\d"_s), twoNumbers(u"\\d\\s+\\d"_s);
    s.replace(of, u"/100*"_s).replace(u'×', u'*').replace(u'÷', u'/').replace(u"**"_s, u"^"_s);
    s.remove(u',');
    if (s.contains(twoNumbers) || s.contains(onlyNumber) || !s.contains(digit))
        return {};
    s.remove(spaces);
    if (s.endsWith(u'='))
        s.chop(1);
    const auto v = Parser(s).run();
    return v ? show(*v, 10) : QString();
}

QString Maths::convert(const QString &text)
{
    static const QRegularExpression re(u"^\\s*(-?[\\d.,]+)\\s*°?([a-z/]+)\\s+(?:in|to|as|=)\\s+°?([a-z/]+)\\s*$"_s, QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(text);
    if (!m.hasMatch())
        return {};
    bool ok;
    const double v = m.captured(1).remove(u',').toDouble(&ok);
    const auto a = units().constFind(m.captured(2).toLower()), b = units().constFind(m.captured(3).toLower());
    if (!ok || a == units().cend() || b == units().cend() || a->kind != b->kind)
        return {};
    double r;
    if (a->kind == 6) {
        const double c = a->factor == 0 ? v : a->factor == 1 ? (v - 32) * 5 / 9 : v - 273.15;
        r = b->factor == 0 ? c : b->factor == 1 ? c * 9 / 5 + 32 : c + 273.15;
    } else {
        r = v * a->factor / b->factor;
    }
    return u"%1 %2 = %3 %4"_s.arg(m.captured(1), m.captured(2), show(r, 6), m.captured(3));
}
