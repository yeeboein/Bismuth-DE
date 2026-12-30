// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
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
    QString code() const;
    QString wallpaper() const;   // the picture file to show

    // {} if the code is not valid, else the settings it holds
    Q_INVOKABLE QVariantMap decode(const QString &code) const;
    Q_INVOKABLE bool useCode(const QString &code);
    // The shell measures its own frames; a computer that can't keep up gets no animations.
    Q_INVOKABLE void reportSlowFrames(double milliseconds);
    Q_INVOKABLE QString dominantColor(const QString &picture) const;

    static QVariantMap palette(const QColor &accent, bool dark);

Q_SIGNALS:
    void changed();

private:
    void update();
    void detectSlow();
    Config *m_config;
    bool m_dark = true;
    QVariantMap m_colors;
    QString m_slowReason;
    QTimer m_clock;
};
