// SPDX-License-Identifier: GPL-3.0-or-later
// Window frames for KWin. Everything about them is a setting: borders, shadow, title bar and buttons.
#include "config.h"
#include "look.h"
#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/Decoration>
#include <KDecoration3/DecorationButton>
#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationSettings>
#include <KDecoration3/DecorationShadow>
#include <KPluginFactory>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QPainter>
#include <QPainterPath>

using namespace KDecoration3;
using namespace Qt::StringLiterals;

namespace
{
// One for all windows. It follows the settings file, so frames change as you drag the slider.
class Shared : public QObject
{
    Q_OBJECT
public:
    Shared()
    {
        read();
        connect(&look, &Look::changed, this, [this] { read(); Q_EMIT changed(); });
        // KWin draws outlines and rounds corners only with a graphics card. Without one, borders are part of the frame.
        auto ask = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Compositor"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
        ask << u"org.kde.kwin.Compositing"_s << u"compositingType"_s;
        auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(ask), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
            const QDBusPendingReply<QDBusVariant> r = *w;
            gl = r.isError() || r.value().variant().toString().startsWith(u"gl"_s);
            w->deleteLater();
            Q_EMIT changed();
        });
    }

    Config config{{}, nullptr, false};
    Look look{&config};
    bool gl = true;

    int height = 34, border = 0, corner = 16, shadowSize = 34, shadowStrength = 60, spacing = 0;
    double opacity = 1, buttonSize = 0.66;
    bool outline = true, onMaximized = false, bold = true, blur = true;
    QString align, buttons, font;
    QColor borderActive, borderInactive, line, bar, barInactive, text, shadowColor;

    std::shared_ptr<DecorationShadow> shadow(bool active)
    {
        if (!m_shadowsReady) {
            m_shadows[0] = draw(std::lround(shadowSize * 0.65));
            m_shadows[1] = draw(shadowSize);
            m_shadowsReady = true;
        }
        return m_shadows[active];
    }

Q_SIGNALS:
    void changed();

private:
    int number(const char *key) const { return config.value(QLatin1StringView(key)).toInt(); }
    bool yes(const char *key) const { return config.value(QLatin1StringView(key)).toBool(); }
    QString word(const char *key) const { return config.value(QLatin1StringView(key)).toString(); }
    QColor colour(const char *key, const QColor &otherwise) const
    {
        const QColor c(word(key));
        return c.isValid() ? c : otherwise;
    }
    void read()
    {
        height = word("titleBar") == u"never" ? 0 : number("titleHeight");
        border = number("winBorder");
        corner = number("winCorner") < 0 ? number("cornerRadius") : number("winCorner");
        shadowSize = number("winShadow");
        shadowStrength = number("winShadowStrength");
        shadowColor = colour("winShadowColor", Qt::black);
        spacing = number("buttonSpacing");
        opacity = number("titleOpacity") / 100.0;
        buttonSize = number("buttonSize") / 100.0;
        outline = yes("winOutline");
        onMaximized = yes("winMaxCorners");
        bold = yes("titleBold");
        blur = yes("blur") && !look.slow();
        align = word("titleAlign");
        buttons = word("buttonStyle");
        font = word("titleFont").isEmpty() ? look.fontFamily() : word("titleFont");
        line = colour("borderColor", look.color(u"line"_s));
        borderActive = colour("winBorderActive", look.color(u"accent"_s));
        borderInactive = colour("winBorderInactive", look.color(u"line"_s));
        bar = colour("titleColor", look.color(u"bg"_s));
        barInactive = colour("titleColorInactive", bar);
        text = colour("titleTextColor", QColor());
        m_shadowsReady = false;
    }
    std::shared_ptr<DecorationShadow> draw(int size) const
    {
        if (size < 2 || shadowStrength == 0)
            return nullptr;
        const int drop = size * 3 / 10, middle = 2 * (corner + size) + 1;
        QImage img(middle + 2 * size, middle + 2 * size, QImage::Format_RGBA64_Premultiplied);   // many faint layers need the depth
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        QColor c = shadowColor;
        c.setAlphaF(shadowStrength / 100.0 * 1.15 / size);
        p.setBrush(c);
        // Many faint rounded squares add up to a soft edge.
        for (int i = 0; i < size; ++i)
            p.drawRoundedRect(QRectF(size, size, middle, middle).adjusted(i - size, i - size, size - i, size - i), corner + size - i, corner + size - i);
        // Nothing under the window itself, or it would show through its corners.
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.setBrush(Qt::black);
        p.drawRoundedRect(QRectF(size, size - drop, middle, middle).adjusted(1, 1, -1, -1), corner, corner);
        p.end();
        auto sh = std::make_shared<DecorationShadow>();
        sh->setPadding(QMarginsF(size, size - drop, size, size + drop));
        sh->setInnerShadowRect(QRectF(img.rect().center(), QSizeF(1, 1)));
        sh->setShadow(img.convertToFormat(QImage::Format_ARGB32_Premultiplied));
        return sh;
    }
    std::shared_ptr<DecorationShadow> m_shadows[2];
    bool m_shadowsReady = false;
};
Shared &shared()
{
    static Shared *s = new Shared;   // KWin unloads plugins at exit; leave this to the process
    return *s;
}
}

class Button : public DecorationButton
{
    Q_OBJECT
public:
    Button(DecorationButtonType type, Decoration *decoration, QObject *parent)
        : DecorationButton(type, decoration, parent)
    {
        connect(this, &DecorationButton::hoveredChanged, this, [this] { update(); });
        connect(this, &DecorationButton::pressedChanged, this, [this] { update(); });
        connect(this, &DecorationButton::checkedChanged, this, [this] { update(); });
        auto *w = decoration->window();
        if (type == DecorationButtonType::Maximize)
            setVisible(w->isMaximizeable()), connect(w, &DecoratedWindow::maximizeableChanged, this, &DecorationButton::setVisible);
        else if (type == DecorationButtonType::Minimize)
            setVisible(w->isMinimizeable()), connect(w, &DecoratedWindow::minimizeableChanged, this, &DecorationButton::setVisible);
        else if (type == DecorationButtonType::Close)
            setVisible(w->isCloseable()), connect(w, &DecoratedWindow::closeableChanged, this, &DecorationButton::setVisible);
        else if (type == DecorationButtonType::Shade)
            setVisible(w->isShadeable()), connect(w, &DecoratedWindow::shadeableChanged, this, &DecorationButton::setVisible);
        else if (type == DecorationButtonType::ContextHelp)
            setVisible(w->providesContextHelp()), connect(w, &DecoratedWindow::providesContextHelpChanged, this, &DecorationButton::setVisible);
        else if (type == DecorationButtonType::ApplicationMenu)
            setVisible(w->hasApplicationMenu()), connect(w, &DecoratedWindow::hasApplicationMenuChanged, this, &DecorationButton::setVisible);
    }
    static DecorationButton *create(DecorationButtonType type, Decoration *decoration, QObject *parent) { return new Button(type, decoration, parent); }

    void paint(QPainter *p, const QRectF &) override
    {
        const Shared &s = shared();
        const Look &look = s.look;
        auto *w = decoration()->window();
        const QRectF g = geometry();
        const double side = g.height() * s.buttonSize;
        const QRectF r(g.center() - QPointF(side / 2, side / 2), QSizeF(side, side));
        if (type() == DecorationButtonType::Spacer)
            return;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (type() == DecorationButtonType::Menu) {
            w->icon().paint(p, r.toRect());
            p->restore();
            return;
        }
        const bool close = type() == DecorationButtonType::Close, over = isHovered() || isPressed();
        QColor ink = s.text.isValid() ? s.text : look.color(u"text"_s);
        if (!w->isActive())
            ink = s.text.isValid() ? QColor::fromRgbF(ink.redF(), ink.greenF(), ink.blueF(), 0.6f) : look.color(u"soft"_s);
        p->setPen(Qt::NoPen);
        if (s.buttons == u"lights") {
            // Coloured dots; the sign inside shows under the pointer.
            const char *name = close ? "bad" : type() == DecorationButtonType::Minimize ? "warn" : type() == DecorationButtonType::Maximize ? "good" : "soft";
            QColor c = look.color(w->isActive() || over ? QString::fromLatin1(name) : u"line"_s);
            p->setBrush(isPressed() ? c.darker(120) : c);
            const double d = side * 0.62;
            p->drawEllipse(QRectF(g.center() - QPointF(d / 2, d / 2), QSizeF(d, d)));
            if (!over) {
                p->restore();
                return;
            }
            ink = c.lightnessF() > 0.5 ? QColor(0, 0, 0, 190) : QColor(255, 255, 255, 220);
        } else if (over || isChecked()) {
            p->setBrush(close && !isChecked() ? look.color(u"bad"_s) : look.color(isPressed() ? u"line"_s : u"hover"_s));
            if (s.buttons == u"full")
                p->drawRect(g);
            else if (s.buttons == u"square")
                p->drawRoundedRect(r, side * 0.22, side * 0.22);
            else
                p->drawEllipse(r);
            if (close && over)
                ink = look.color(u"bg"_s);
        }
        p->setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        const double k = side * (s.buttons == u"lights" ? 0.13 : 0.17);
        const QPointF c = r.center();
        switch (type()) {
        case DecorationButtonType::Close:
            p->drawLine(c + QPointF(-k, -k), c + QPointF(k, k));
            p->drawLine(c + QPointF(k, -k), c + QPointF(-k, k));
            break;
        case DecorationButtonType::Maximize:
            if (w->isMaximized()) {
                p->drawRoundedRect(QRectF(c.x() - k * 1.1, c.y() - k * 0.6, k * 1.7, k * 1.7), 1.5, 1.5);
                p->drawPolyline(QPolygonF({c + QPointF(-k * 0.5, -k * 1.1), c + QPointF(k * 1.1, -k * 1.1), c + QPointF(k * 1.1, k * 0.5)}));
            } else {
                p->drawRoundedRect(QRectF(c.x() - k, c.y() - k, 2 * k, 2 * k), 1.5, 1.5);
            }
            break;
        case DecorationButtonType::Minimize:
            p->drawLine(c + QPointF(-k, 0), c + QPointF(k, 0));
            break;
        case DecorationButtonType::KeepAbove:
            p->drawPolyline(QPolygonF({c + QPointF(-k, k * 0.5), c + QPointF(0, -k * 0.5), c + QPointF(k, k * 0.5)}));
            break;
        case DecorationButtonType::KeepBelow:
            p->drawPolyline(QPolygonF({c + QPointF(-k, -k * 0.5), c + QPointF(0, k * 0.5), c + QPointF(k, -k * 0.5)}));
            break;
        case DecorationButtonType::Shade:
            p->drawLine(c + QPointF(-k, -k), c + QPointF(k, -k));
            p->drawPolyline(QPolygonF({c + QPointF(-k * 0.8, k), c + QPointF(0, k * 0.2), c + QPointF(k * 0.8, k)}));
            break;
        case DecorationButtonType::ApplicationMenu:
            for (double y : {-0.9, 0.0, 0.9})
                p->drawLine(c + QPointF(-k, k * y), c + QPointF(k, k * y));
            break;
        case DecorationButtonType::ContextHelp: {
            QFont f = p->font();
            f.setPixelSize(std::max(8, int(side * 0.6)));
            f.setWeight(QFont::DemiBold);
            p->setFont(f);
            p->drawText(r, Qt::AlignCenter, u"?"_s);
            break;
        }
        default:   // on all workspaces: a dot
            p->setBrush(ink);
            p->drawEllipse(c, k * 0.5, k * 0.5);
        }
        p->restore();
    }
};

class Frame : public Decoration
{
    Q_OBJECT
public:
    explicit Frame(QObject *parent = nullptr, const QVariantList &args = {})
        : Decoration(parent, args)
    {
    }
    bool init() override
    {
        auto *w = window();
        m_left = new DecorationButtonGroup(DecorationButtonGroup::Position::Left, this, &Button::create);
        m_right = new DecorationButtonGroup(DecorationButtonGroup::Position::Right, this, &Button::create);
        const auto again = [this] { layout(); update(); };
        connect(w, &DecoratedWindow::captionChanged, this, [this] { update(titleBar()); });
        connect(w, &DecoratedWindow::activeChanged, this, again);
        for (auto s : {&DecoratedWindow::widthChanged, &DecoratedWindow::heightChanged})
            connect(w, s, this, &Frame::layout);
        connect(w, &DecoratedWindow::maximizedChanged, this, &Frame::layout);
        connect(w, &DecoratedWindow::adjacentScreenEdgesChanged, this, &Frame::layout);
        connect(&shared(), &Shared::changed, this, again);
        connect(settings().get(), &DecorationSettings::reconfigured, this, again);
        connect(settings().get(), &DecorationSettings::decorationButtonsLeftChanged, this, &Frame::layout);
        connect(settings().get(), &DecorationSettings::decorationButtonsRightChanged, this, &Frame::layout);
        layout();
        return true;
    }
    void paint(QPainter *p, const QRectF &) override
    {
        const Shared &s = shared();
        auto *w = window();
        const QRectF bar = titleBar();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        if (borderLeft() > 0) {   // borders that are part of the frame
            QPainterPath all, inside;
            all.addRect(QRectF(QPointF(0, 0), size()));
            inside.addRect(QRectF(borderLeft(), bar.top(), size().width() - 2 * borderLeft(), size().height() - bar.top() - borderBottom()));
            p->fillPath(all - inside, w->isActive() ? s.borderActive : s.borderInactive);
        }
        if (bar.height() > 0) {
            QColor back = w->isActive() ? s.bar : s.barInactive;
            back.setAlphaF(s.opacity);
            p->setBrush(back);
            p->drawRect(bar);   // KWin rounds the corners of the whole window; the bar only has to reach them
        }
        if (bar.height() > 0 && s.align != u"hidden") {
            QFont f(s.font, s.look.fontSize());
            f.setWeight(w->isActive() && s.bold ? QFont::DemiBold : QFont::Normal);
            p->setFont(f);
            QColor ink = s.text.isValid() ? s.text : s.look.color(w->isActive() ? u"text"_s : u"soft"_s);
            if (s.text.isValid() && !w->isActive())
                ink.setAlphaF(0.6f);
            p->setPen(ink);
            // Between the buttons; a centred title sits in the middle of the window when there is room for that.
            const double l = m_left->geometry().right() + 10, r = m_right->geometry().left() - 10;
            QRectF space(l, bar.top(), r - l, bar.height());
            const QString caption = p->fontMetrics().elidedText(w->caption(), Qt::ElideMiddle, int(space.width()));
            const double side = std::max(l - bar.left(), bar.right() - r);
            if (s.align == u"center" && p->fontMetrics().horizontalAdvance(caption) <= bar.width() - 2 * side)
                space = bar.adjusted(side, 0, -side, 0);
            p->drawText(space, (s.align == u"left" ? Qt::AlignLeft : s.align == u"right" ? Qt::AlignRight : Qt::AlignHCenter) | Qt::AlignVCenter | Qt::TextSingleLine, caption);
        }
        p->restore();
        if (bar.height() > 0) {
            m_left->paint(p, bar);
            m_right->paint(p, bar);
        }
    }

private:
    void layout()
    {
        Shared &s = shared();
        auto *w = window();
        const bool full = w->isMaximized();
        const double border = full && !s.onMaximized ? 0 : s.border;
        // Rounded borders are KWin's outline around the frame. On a maximised window that would be off the screen.
        const bool inFrame = border > 0 && (full || !s.gl);
        const double b = inFrame ? border : 0;
        setBorders(QMarginsF(b, b + s.height, b, b));
        setResizeOnlyBorders(full ? QMarginsF() : QMarginsF(8 - std::min(8.0, b), 4, 8 - std::min(8.0, b), 8 - std::min(8.0, b)));
        setTitleBar(QRectF(b, b, w->width(), s.height));
        const BorderRadius radius(full ? 0 : s.corner);
        setBorderRadius(radius);
        const QColor line = border > 0 ? (w->isActive() ? s.borderActive : s.borderInactive) : s.line;
        const double thick = full || inFrame ? 0 : border > 0 ? border : s.outline ? 1 : 0;
        setBorderOutline(thick > 0 ? BorderOutline(thick, line, radius) : BorderOutline());
        setShadow(s.shadow(w->isActive()));
        setOpaque(s.opacity >= 1);
        setBlurRegion(s.opacity < 1 && s.blur ? QRegion(titleBar().toAlignedRect()) : QRegion());
        const double each = s.buttons == u"full" ? s.height * 1.3 : s.buttons == u"lights" ? s.height * 0.66 : s.height * 0.94;
        for (auto *g : {m_left, m_right}) {
            g->setSpacing(s.spacing);
            const auto buttons = g->buttons();
            for (auto *button : buttons)
                button->setGeometry(QRectF(0, 0, button->type() == DecorationButtonType::Spacer ? each / 2 : each, s.height));
        }
        const double inset = b + (s.buttons == u"full" ? 0 : std::clamp((full ? 0 : s.corner) * 0.35, 2.0, 12.0));
        m_left->setPos(QPointF(inset, b));
        m_right->setPos(QPointF(w->width() + 2 * b - m_right->geometry().width() - inset, b));
    }
    DecorationButtonGroup *m_left = nullptr, *m_right = nullptr;
};

K_PLUGIN_FACTORY_WITH_JSON(FrameFactory, "decoration.json", registerPlugin<Frame>();)
#include "decoration.moc"
