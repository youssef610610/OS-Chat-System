#pragma once

#include <QtWidgets>

namespace ChatUI {

// ---------- Palette (matches Local.cpp) ----------
inline const QColor INK("#231E4D");
inline const QColor VIOLET("#6C4CF1");
inline const QColor BLUE("#3D7BFF");
inline const QColor CORAL("#FF7A59");
inline const QColor PINK("#FF4F8B");
inline const QColor PAPER("#EEF0FA");
inline const QColor MUTED("#8A87A8");

inline constexpr const char* FIELD_STYLE =
    "QLineEdit { background: white; color: #231E4D; border: 2px solid #DAD8EE;"
    " border-radius: 22px; padding: 0 18px; font-size: 15px; }"
    "QLineEdit:focus { border-color: #6C4CF1; }"
    "QLineEdit:disabled { background: #F4F4FA; color: #9A97B5; border-color: #E3E1F2; }";

inline constexpr const char* PRIMARY_BUTTON_STYLE =
    "QPushButton { background: #6C4CF1; color: white; border: none; border-radius: 22px;"
    " font-size: 15px; font-weight: bold; padding: 0 20px; }"
    "QPushButton:hover { background: #5B3BE0; }"
    "QPushButton:pressed { background: #4C2ECC; }"
    "QPushButton:disabled { background: #BDB6E8; }";

inline constexpr const char* SECONDARY_BUTTON_STYLE =
    "QPushButton { background: white; color: #231E4D; border: 2px solid #DAD8EE;"
    " border-radius: 22px; font-size: 14px; font-weight: bold; padding: 0 18px; }"
    "QPushButton:hover { border-color: #6C4CF1; color: #6C4CF1; }"
    "QPushButton:pressed { background: #F2F0FD; }";

inline constexpr const char* HEADER_STYLE =
    "#header { background: #231E4D; }"
    "QLabel { color: white; background: transparent; }"
    "QPushButton { color: white; background: rgba(255,255,255,25); border: none;"
    " border-radius: 17px; font-size: 16px; }"
    "QPushButton:hover { background: rgba(255,255,255,60); }"
    "QPushButton:pressed { background: rgba(255,255,255,85); }";

inline constexpr const char* SCROLLBAR_STYLE =
    "QScrollBar:vertical { background: #EEF0FA; width: 8px; }"
    "QScrollBar::handle:vertical { background: #C4C0E4; border-radius: 4px; min-height: 30px; }"
    "QScrollBar::add-line, QScrollBar::sub-line { height: 0; }";

// Draws a HiDPI circle avatar with a gradient and centered initials
inline QPixmap avatar(const QString& label, int size,
                      const QColor& startColor = CORAL,
                      const QColor& endColor = PINK)
{
    QPixmap pix(size * 2, size * 2);
    pix.setDevicePixelRatio(2);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    QLinearGradient g(0, 0, size, size);
    g.setColorAt(0, startColor);
    g.setColorAt(1, endColor);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(0, 0, size, size);

    QString initials = label.trimmed();
    if (initials.size() > 2) {
        initials = initials.left(1);
    }
    initials = initials.toUpper();

    QFont f = p.font();
    f.setPixelSize(initials.size() == 2 ? (size * 38 / 100) : (size * 45 / 100));
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, size, size), Qt::AlignCenter, initials);
    return pix;
}

inline QPushButton* makeHeaderButton(const QString& text, const QString& tooltip)
{
    auto* btn = new QPushButton(text);
    btn->setFixedSize(34, 34);
    btn->setToolTip(tooltip);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFocusPolicy(Qt::NoFocus);
    return btn;
}

inline void centerOnScreen(QWidget* widget)
{
    if (!widget) return;
    QScreen* screen = widget->screen();
    if (!screen) screen = QGuiApplication::primaryScreen();
    if (!screen) return;

    QRect avail = screen->availableGeometry();
    QSize sz = widget->size();
    if (sz.isEmpty()) sz = widget->sizeHint();

    int x = avail.x() + (avail.width() - sz.width()) / 2;
    int y = avail.y() + (avail.height() - sz.height()) / 2;
    widget->move(x, y);
}

// ---------- One message bubble ----------
class Bubble : public QWidget
{
public:
    Bubble(const QString& sender, const QString& text, bool mine)
        : sender(mine ? QString() : sender), mine(mine),
          time(QDateTime::currentDateTime().toString("hh:mm"))
    {
        QFont f = font();
        f.setPixelSize(15);
        doc.setDefaultFont(f);
        doc.setDocumentMargin(0);

        QTextOption opt;
        opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        // Arabic starts from the right, English from the left
        opt.setTextDirection(text.isRightToLeft() ? Qt::RightToLeft : Qt::LeftToRight);
        opt.setAlignment(text.isRightToLeft() ? Qt::AlignRight | Qt::AlignAbsolute
                                              : Qt::AlignLeft | Qt::AlignAbsolute);
        doc.setDefaultTextOption(opt);
        doc.setPlainText(text);

        QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return layoutText(w).height(); }
    QSize sizeHint() const override { return QSize(400, heightForWidth(width())); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QSize box = layoutText(width());
        qreal x = mine ? width() - box.width() : 0;
        QRectF r(x, 0, box.width(), box.height() - 2);

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        // Rounded box with one sharp corner pointing to the sender
        QPainterPath path;
        path.setFillRule(Qt::WindingFill);
        path.addRoundedRect(r, 16, 16);
        path.addRect(mine ? QRectF(r.right() - 16, r.bottom() - 16, 16, 16)
                          : QRectF(r.left(), r.bottom() - 16, 16, 16));
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0, mine ? VIOLET : Qt::white);
        g.setColorAt(1, mine ? BLUE : Qt::white);
        p.fillPath(path.simplified(), g);

        qreal y = 8;
        QFont small = font();
        small.setPixelSize(12);
        if (!sender.isEmpty()) {
            small.setBold(true);
            p.setFont(small);
            p.setPen(QColor("#E8486F"));
            p.drawText(QRectF(x + 14, y, box.width() - 28, 18), Qt::AlignLeft, sender);
            y += 20;
        }

        QAbstractTextDocumentLayout::PaintContext ctx;
        ctx.palette.setColor(QPalette::Text, mine ? Qt::white : INK);
        p.save();
        p.translate(x + 14, y);
        doc.documentLayout()->draw(&p, ctx);
        p.restore();

        small.setBold(false);
        small.setPixelSize(11);
        p.setFont(small);
        p.setPen(mine ? QColor(255, 255, 255, 180) : MUTED);
        p.drawText(r.adjusted(14, 0, -12, -5), Qt::AlignRight | Qt::AlignBottom, time);
    }

private:
    QSize layoutText(int available) const
    {
        int maxText = qMax(80, available * 72 / 100 - 28);
        doc.setTextWidth(-1);
        int textW = qMin(maxText, int(doc.idealWidth()) + 2);

        QFont small = font();
        small.setPixelSize(12);
        small.setBold(true);
        int nameW = QFontMetrics(small).horizontalAdvance(sender) + 4;
        textW = qMax(textW, qMax(44, qMin(maxText, nameW)));
        doc.setTextWidth(textW);

        int h = 8 + int(doc.size().height()) + 22 + (sender.isEmpty() ? 0 : 20);
        return QSize(textW + 28, h);
    }

    QString sender;
    bool mine;
    QString time;
    mutable QTextDocument doc;
};

// ---------- Centered system notice pill ----------
class SystemNotice : public QLabel
{
public:
    explicit SystemNotice(const QString& text, bool isWarning = false)
        : QLabel(text)
    {
        setTextFormat(Qt::PlainText);
        setAlignment(Qt::AlignCenter);
        setWordWrap(true);
        setMaximumWidth(460);
        if (isWarning) {
            setStyleSheet(
                "QLabel { background: #FFF1EE; color: #C93B2B; border: 1px solid #FFD2C8;"
                " border-radius: 12px; padding: 6px 14px; font-size: 12px; }");
        } else {
            setStyleSheet(
                "QLabel { background: rgba(255, 255, 255, 230); color: #6B678F;"
                " border: 1px solid #DFDCF2; border-radius: 12px; padding: 6px 14px;"
                " font-size: 12px; }");
        }
    }
};

// ---------- Chat background with small drawings ----------
class Wallpaper : public QWidget
{
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), PAPER);
        p.setPen(QPen(QColor(108, 76, 241, 30), 1.6));

        for (int y = 20, row = 0; y < height(); y += 72, ++row) {
            for (int x = (row % 2) * 42 + 14; x < width(); x += 84) {
                if ((x / 84 + row) % 2 == 0) {        // tiny speech bubble
                    p.drawRoundedRect(x, y, 26, 18, 8, 8);
                    p.drawLine(x + 6, y + 18, x + 3, y + 24);
                } else {                              // tiny paper plane
                    QPolygonF plane;
                    plane << QPointF(x, y + 9) << QPointF(x + 26, y)
                          << QPointF(x + 16, y + 24) << QPointF(x + 11, y + 14);
                    p.drawPolygon(plane);
                }
            }
        }
    }
};

// ---------- Round send button ----------
class SendButton : public QPushButton
{
public:
    SendButton()
    {
        setFixedSize(46, 46);
        setCursor(Qt::PointingHandCursor);
        setToolTip("Send / إرسال");
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);

        QColor bg = !isEnabled() ? QColor("#CFCBE5")
                  : isDown()     ? CORAL.darker(115)
                  : underMouse() ? CORAL.darker(105)
                                 : CORAL;
        p.setBrush(bg);
        p.drawEllipse(rect());

        QPolygonF plane;
        plane << QPointF(14, 13) << QPointF(35, 23) << QPointF(14, 33)
              << QPointF(18, 23);
        p.setBrush(Qt::white);
        p.drawPolygon(plane);
    }
};

} // namespace ChatUI
