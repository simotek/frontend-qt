#pragma once

#include <QLabel>
#include <QPainter>
#include <QResizeEvent>
#include <QTimer>

class QMarqueeLabel : public QLabel
{
    Q_OBJECT

public:
    explicit QMarqueeLabel(QWidget* parent = nullptr)
        : QLabel(parent)
    {
        connect(&m_timer, &QTimer::timeout, this, &QMarqueeLabel::onTimer);
    }

    explicit QMarqueeLabel(const QString& text, QWidget* parent = nullptr)
        : QLabel(text, parent)
    {
        connect(&m_timer, &QTimer::timeout, this, &QMarqueeLabel::onTimer);
    }

    void setText(const QString& text)
    {
        QLabel::setText(text);
        m_offset = 0;
        m_pauseTicks = 45; // ~1.35s pause before scrolling
        checkScroll();
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QLabel::resizeEvent(event);
        checkScroll();
    }

    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::TextAntialiasing);

        QString const t = text();
        if (t.isEmpty())
            return;

        QRect const r = rect();
        int const textWidth = fontMetrics().horizontalAdvance(t);

        if (textWidth <= r.width())
        {
            painter.drawText(r, Qt::AlignCenter, t);
        }
        else
        {
            painter.setClipRect(r);
            int const y = (r.height() + fontMetrics().ascent() - fontMetrics().descent()) / 2;
            int const gap = 50;

            painter.drawText(r.left() - m_offset, y, t);
            painter.drawText(r.left() - m_offset + textWidth + gap, y, t);
        }
    }

private slots:
    void onTimer()
    {
        if (m_pauseTicks > 0)
        {
            --m_pauseTicks;
            return;
        }

        int const textWidth = fontMetrics().horizontalAdvance(text());
        int const gap = 50;
        ++m_offset;
        if (m_offset >= textWidth + gap)
        {
            m_offset = 0;
            m_pauseTicks = 45; // Pause again at start of loop
        }
        update();
    }

private:
    void checkScroll()
    {
        int const textWidth = fontMetrics().horizontalAdvance(text());
        if (textWidth > width() && !text().isEmpty())
        {
            if (!m_timer.isActive())
            {
                m_timer.start(30);
            }
        }
        else
        {
            m_timer.stop();
            m_offset = 0;
            update();
        }
    }

    QTimer m_timer;
    int m_offset{0};
    int m_pauseTicks{0};
};
