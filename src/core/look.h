// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
class Config;

// The colours, corner size and timing everything is drawn with, worked out from a handful of settings,
// and the short code that carries a whole look.
class Look : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY changed)
    Q_PROPERTY(bool animate READ animate NOTIFY changed)
    Q_PROPERTY(int duration READ duration NOTIFY changed)
    Q_PROPERTY(bool slow READ slow NOTIFY changed)
    Q_PROPERTY(QString slowReason READ slowReason NOTIFY changed)
    Q_PROPERTY(QString code READ code NOTIFY changed)
    Q_PROPERTY(bool kdeLayout READ kdeLayout NOTIFY changed)   // Plasma's own panel and desktop
    Q_PROPERTY(bool ownTheme READ ownTheme NOTIFY changed)     // false: colours, fonts and icons are KDE's
    Q_PROPERTY(bool ownFrames READ ownFrames NOTIFY changed)   // false: window frames are KDE's
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY changed)
    Q_PROPERTY(int fontSize READ fontSize NOTIFY changed)
    Q_PROPERTY(QString wallpaper READ wallpaper NOTIFY changed)
public:
    explicit Look(Config *config, QObject *parent = nullptr);

    bool dark() const { return m_dark; }
    QVariantMap colors() const { return m_colors; }
    QColor color(const QString &name) const { return m_colors.value(name).value<QColor>(); }
    bool animate() const;
    int duration() const;   // 0 when animations are off
    bool slow() const { return !m_slowReason.isEmpty(); }
    QString slowReason() const { return m_slowReason; }
    bool kdeLayout() const;
    bool ownTheme() const { return own("theme"); }
    bool ownFrames() const { return own("frames"); }
    QString fontFamily() const { return m_font.first; }
    int fontSize() const { return m_font.second; }
    QString code() const;
    QString wallpaper() const;   // the picture file to show

    // Everything that changes along with the layout, as one step to undo.
    Q_INVOKABLE QVariantMap layoutSettings(const QString &layout) const;
    // {} if the code is not valid, else the settings it holds
    Q_INVOKABLE QVariantMap decode(const QString &code) const;
    Q_INVOKABLE bool useCode(const QString &code);
    // The shell measures its own frames; a computer that can't keep up gets no animations.
    Q_INVOKABLE void reportSlowFrames(double milliseconds);
    Q_INVOKABLE QString dominantColor(const QString &picture) const;

    // own: colours somebody chose for themselves, by name, which win over the ones worked out from the accent
    static QVariantMap palette(const QColor &accent, bool dark, const QHash<QString, QColor> &own = {});

Q_SIGNALS:
    void changed();

private:
    void update();
    void readKde();
    bool own(const char *key) const;
    void detectSlow();
    Config *m_config;
    bool m_dark = true;
    QVariantMap m_colors;
    std::pair<QString, int> m_font;
    QString m_slowReason;
    QTimer m_clock;
};
