// SPDX-License-Identifier: GPL-3.0-or-later
// Window frames for KWin: a quiet title bar, round buttons, and the corner size everything else uses.
#include "config.h"
#include "look.h"
#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/Decoration>
#include <KDecoration3/DecorationButton>
#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationSettings>
#include <KDecoration3/DecorationShadow>
#include <KPluginFactory>
#include <QPainter>
#include <QPainterPath>

using namespace KDecoration3;
using namespace Qt::StringLiterals;

namespace
{
// One for all windows. It follows the settings file, so frames change as you drag the slider.
struct Shared {
    Config config;
    Look look{&config};
    std::shared_ptr<DecorationShadow> shadows[2];
    int shadowRadius = -1;
};
Shared &shared()
{
    static Shared *s = new Shared;   // KWin unloads plugins at exit; leave this to the process
    return *s;
}

std::shared_ptr<DecorationShadow> shadow(bool active)
{
    Shared &s = shared();
    const int radius = s.config.value(u"cornerRadius"_s).toInt();
    if (s.shadowRadius != radius) {
        s.shadowRadius = radius;
        for (int a = 0; a < 2; ++a) {
            const int size = a ? 34 : 22, drop = a ? 10 : 6, middle = 2 * (radius + size) + 1;
            QImage img(middle + 2 * size, middle + 2 * size, QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::transparent);
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            // Many faint rounded squares add up to a soft edge.
            for (int i = 0; i < size; ++i) {
                p.setBrush(QColor(0, 0, 0, a ? 5 : 4));
                const QRectF r = QRectF(size, size, middle, middle).adjusted(i - size, i - size, size - i, size - i);
                p.drawRoundedRect(r, radius + size - i, radius + size - i);
            }
            // Nothing under the window itself, or it would show through its corners.
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.setBrush(Qt::black);
            p.drawRoundedRect(QRectF(size, size - drop, middle, middle).adjusted(1, 1, -1, -1), radius, radius);
            p.end();
            auto sh = std::make_shared<DecorationShadow>();
            sh->setPadding(QMarginsF(size, size - drop, size, size + drop));
            sh->setInnerShadowRect(QRectF(img.rect().center(), QSizeF(1, 1)));
            sh->setShadow(img);
            s.shadows[a] = sh;
        }
    }
    return s.shadows[active];
}
}

class Frame;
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
    }
    static DecorationButton *create(DecorationButtonType type, Decoration *decoration, QObject *parent) { return new Button(type, decoration, parent); }

    void paint(QPainter *p, const QRectF &) override
    {
        const Look &look = shared().look;
        auto *w = decoration()->window();
        const QRectF g = geometry();
        const QRectF r = QRectF(0, 0, g.height() * 0.66, g.height() * 0.66).translated(g.center() - QPointF(g.height() * 0.33, g.height() * 0.33));
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (type() == DecorationButtonType::Menu) {
            w->icon().paint(p, r.toRect());
            p->restore();
            return;
        }
        const bool close = type() == DecorationButtonType::Close;
        if (isHovered() || isPressed() || isChecked()) {
            QColor c = close && !isChecked() ? look.color(u"bad"_s) : look.color(isPressed() ? u"line"_s : u"hover"_s);
            p->setPen(Qt::NoPen);
            p->setBrush(c);
            p->drawEllipse(r);
        }
        QColor ink = look.color(w->isActive() ? u"text"_s : u"soft"_s);
        if (close && (isHovered() || isPressed()))
            ink = look.color(u"bg"_s);
        p->setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        const double k = r.width() * 0.17;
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
        default:   // on all workspaces and the rest: a dot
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
        connect(w, &DecoratedWindow::captionChanged, this, [this] { update(titleBar()); });
        connect(w, &DecoratedWindow::activeChanged, this, [this] { layout(); update(); });
        connect(w, &DecoratedWindow::widthChanged, this, &Frame::layout);
        connect(w, &DecoratedWindow::maximizedChanged, this, &Frame::layout);
        connect(w, &DecoratedWindow::adjacentScreenEdgesChanged, this, &Frame::layout);
        connect(&shared().look, &Look::changed, this, [this] { layout(); update(); });
        connect(settings().get(), &DecorationSettings::reconfigured, this, [this] { layout(); update(); });
        connect(settings().get(), &DecorationSettings::decorationButtonsLeftChanged, this, &Frame::layout);
        connect(settings().get(), &DecorationSettings::decorationButtonsRightChanged, this, &Frame::layout);
        layout();
        return true;
    }
    void paint(QPainter *p, const QRectF &) override
    {
        const Look &look = shared().look;
        auto *w = window();
        const QRectF bar = titleBar();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(look.color(u"bg"_s));
        // KWin rounds the corners of the whole window; the bar only has to reach them.
        p->drawRect(QRectF(0, 0, bar.width(), borderTop()));
        QFont f(shared().config.value(u"fontFamily"_s).toString(), shared().config.value(u"fontSize"_s).toInt());
        f.setWeight(w->isActive() ? QFont::DemiBold : QFont::Normal);
        p->setFont(f);
        p->setPen(look.color(w->isActive() ? u"text"_s : u"soft"_s));
        // Centred in the window when there is room, otherwise in what the buttons leave.
        const double side = std::max(m_left->geometry().right(), bar.width() - m_right->geometry().left()) + 8;
        QRectF space(side, 0, bar.width() - 2 * side, bar.height());
        const QString caption = p->fontMetrics().elidedText(w->caption(), Qt::ElideMiddle, int(bar.width() - m_left->geometry().right() - (bar.width() - m_right->geometry().left()) - 24));
        if (p->fontMetrics().horizontalAdvance(caption) > space.width())
            space = QRectF(m_left->geometry().right() + 12, 0, m_right->geometry().left() - m_left->geometry().right() - 24, bar.height());
        p->drawText(space, Qt::AlignCenter | Qt::TextSingleLine, caption);
        p->restore();
        m_left->paint(p, bar);
        m_right->paint(p, bar);
    }

private:
    void layout()
    {
        const Config &c = shared().config;
        auto *w = window();
        const double height = c.value(u"titleHeight"_s).toInt();
        setBorders(QMarginsF(0, height, 0, 0));
        setResizeOnlyBorders(w->isMaximized() ? QMarginsF() : QMarginsF(8, 4, 8, 8));
        setTitleBar(QRectF(0, 0, w->width(), height));
        const double r = w->isMaximized() ? 0 : c.value(u"cornerRadius"_s).toInt();
        setBorderRadius(BorderRadius(r));
        setBorderOutline(w->isMaximized() ? BorderOutline() : BorderOutline(1, shared().look.color(u"line"_s), BorderRadius(r)));
        setShadow(::shadow(w->isActive()));
        for (auto *g : {m_left, m_right}) {
            const auto buttons = g->buttons();
            for (auto *b : buttons)
                b->setGeometry(QRectF(0, 0, height * 0.94, height));
        }
        const double inset = std::clamp(r * 0.35, 2.0, 12.0);
        m_left->setPos(QPointF(inset, 0));
        m_right->setPos(QPointF(w->width() - m_right->geometry().width() - inset, 0));
    }
    DecorationButtonGroup *m_left = nullptr, *m_right = nullptr;
};

K_PLUGIN_FACTORY_WITH_JSON(FrameFactory, "decoration.json", registerPlugin<Frame>();)
#include "decoration.moc"
