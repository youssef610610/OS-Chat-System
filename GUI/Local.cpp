#include <QtWidgets>
#include <memory>
#include <cstring>
#include "ChatManager.h"

// ---------- Colors ----------
static const QColor INK("#231E4D"), VIOLET("#6C4CF1"), BLUE("#3D7BFF"),
                    CORAL("#FF7A59"), PAPER("#EEF0FA"), MUTED("#8A87A8");

static const char* FIELD_STYLE =
    "QLineEdit { background: white; color: #231E4D; border: 2px solid #DAD8EE;"
    " border-radius: 22px; padding: 0 18px; font-size: 15px; }"
    "QLineEdit:focus { border-color: #6C4CF1; }";

// Draws a circle with the first letter of the name
static QPixmap avatar(const QString& name, int size)
{
    QPixmap pix(size * 2, size * 2);
    pix.setDevicePixelRatio(2);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, size, size);
    g.setColorAt(0, CORAL);
    g.setColorAt(1, QColor("#FF4F8B"));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(0, 0, size, size);
    QFont f = p.font();
    f.setPixelSize(size * 45 / 100);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, size, size), Qt::AlignCenter, name.left(1).toUpper());
    return pix;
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
    // Calculates the bubble size for the available width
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
        p.setBrush(isDown() ? CORAL.darker(115) : underMouse() ? CORAL.darker(105) : CORAL);
        p.drawEllipse(rect());
        QPolygonF plane;
        plane << QPointF(14, 13) << QPointF(35, 23) << QPointF(14, 33)
              << QPointF(18, 23);
        p.setBrush(Qt::white);
        p.drawPolygon(plane);
    }
};

// ---------- Knows who is on the other side ----------
// The chat backend does not store user names, so each window writes its own
// name in a small shared memory: one place for each user slot.
class Presence
{
public:
    void join(int mySlot, const QString& myName)
    {
        slot = mySlot;
        if (!names.openOrCreate() || !state.openOrCreate()) return;
        char* place = at(slot);
        std::memset(place, 0, MAX_SENDER_LEN);
        std::strncpy(place, myName.toUtf8().constData(), MAX_SENDER_LEN - 1);
    }

    void leave()
    {
        if (slot >= 0 && names.getData()) std::memset(at(slot), 0, MAX_SENDER_LEN);
        slot = -1;
    }

    // Empty string means the other user is not connected
    QString otherName() const
    {
        if (slot < 0 || !names.getData() || !state.getData()) return QString();
        int other = 1 - slot;
        if (!state.getData()->slot_taken[other]) return QString();
        char copy[MAX_SENDER_LEN + 1] = {};
        std::memcpy(copy, at(other), MAX_SENDER_LEN);
        return QString::fromUtf8(copy);
    }

private:
    char* at(int i) const
    {
        return reinterpret_cast<char*>(names.getData()) + i * MAX_SENDER_LEN;
    }

    SharedMemoryManager names{"/os_chat_names", 2 * MAX_SENDER_LEN};
    SharedMemoryManager state{"/os_chat_shm"};  // created by ChatManager
    int slot = -1;
};

// ---------- Chat window ----------
class ChatWindow : public QWidget
{
public:
    explicit ChatWindow(const QString& username) : name(username)
    {
        setWindowTitle("OS Chat");

        // Header
        auto* header = new QFrame;
        header->setObjectName("header");
        header->setStyleSheet(
            "#header { background: #231E4D; }"
            "QLabel { color: white; background: transparent; }"
            "QPushButton { color: white; background: rgba(255,255,255,25); border: none;"
            " border-radius: 17px; font-size: 18px; }"
            "QPushButton:hover { background: rgba(255,255,255,60); }");
        // The header shows the OTHER user, filled by updateHeader()
        pic = new QLabel;
        title = new QLabel;
        title->setTextFormat(Qt::PlainText);
        title->setAlignment(Qt::AlignLeft | Qt::AlignAbsolute);
        title->setStyleSheet("font-size: 16px; font-weight: bold;");
        sub = new QLabel;
        sub->setStyleSheet("font-size: 12px; color: #B9B4E8;");
        auto* titles = new QVBoxLayout;
        titles->setSpacing(1);
        titles->addWidget(title);
        titles->addWidget(sub);
        auto* full = new QPushButton("⛶");
        full->setFixedSize(34, 34);
        full->setToolTip("Full screen / ملء الشاشة (F11)");
        full->setFocusPolicy(Qt::NoFocus);
        auto* top = new QHBoxLayout(header);
        top->setContentsMargins(16, 10, 16, 10);
        top->setSpacing(12);
        top->addWidget(pic);
        top->addLayout(titles);
        top->addStretch();
        top->addWidget(full);

        // Messages
        auto* wall = new Wallpaper;
        messages = new QVBoxLayout;
        messages->setSpacing(6);
        empty = new QLabel("No messages yet. Say hello!\nلسه مفيش رسايل، قول أهلا!");
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet("background: white; color: #6B678F; border-radius: 14px;"
                             " padding: 12px 18px; font-size: 13px;");
        messages->addWidget(empty, 0, Qt::AlignHCenter);
        auto* page = new QVBoxLayout(wall);
        page->setContentsMargins(18, 14, 18, 14);
        page->addStretch();
        page->addLayout(messages);

        scroll = new QScrollArea;
        scroll->setWidget(wall);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->verticalScrollBar()->setStyleSheet(
            "QScrollBar:vertical { background: #EEF0FA; width: 8px; }"
            "QScrollBar::handle:vertical { background: #C4C0E4; border-radius: 4px; min-height: 30px; }"
            "QScrollBar::add-line, QScrollBar::sub-line { height: 0; }");
        // Always jump to the newest message
        connect(scroll->verticalScrollBar(), &QScrollBar::rangeChanged, this,
                [this](int, int max) { scroll->verticalScrollBar()->setValue(max); });

        // Input bar
        auto* bar = new QFrame;
        bar->setObjectName("bar");
        bar->setStyleSheet("#bar { background: #E2E1F4; }");
        input = new QLineEdit;
        input->setFixedHeight(46);
        input->setStyleSheet(FIELD_STYLE);
        input->setPlaceholderText("Type a message  |  اكتب رسالة");
        auto* sendButton = new SendButton;
        auto* bottom = new QHBoxLayout(bar);
        bottom->setContentsMargins(12, 10, 12, 10);
        bottom->setSpacing(10);
        bottom->addWidget(input);
        bottom->addWidget(sendButton);

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(header);
        layout->addWidget(scroll, 1);
        layout->addWidget(bar);

        auto toggleFull = [this] { isFullScreen() ? showNormal() : showFullScreen(); };
        connect(full, &QPushButton::clicked, this, toggleFull);
        connect(new QShortcut(QKeySequence(Qt::Key_F11), this), &QShortcut::activated,
                this, toggleFull);
        connect(sendButton, &QPushButton::clicked, this, [this] { send(); });
        connect(input, &QLineEdit::returnPressed, this, [this] { send(); });

        // Check twice a second if the other user joined or left
        auto* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this] { updateHeader(); });
        timer->start(500);
        updateHeader();

        setMinimumSize(360, 420);
        resize(680, 720);
        input->setFocus();
    }

    ~ChatWindow()
    {
        presence.leave();
        chat.reset(); // stops the receiver thread and frees the user slot
    }

    bool connectToChat()
    {
        std::string user = name.toStdString();
        chat = std::make_unique<ChatManager>(user);

        // Runs on the receiver thread, so forward the message to the GUI thread
        bool ok = chat->start([this](const Message& msg) {
            QString sender = QString::fromUtf8(msg.sender);
            QString text = QString::fromUtf8(msg.text);

            QMetaObject::invokeMethod(this, [this, sender, text] {
                addMessage(sender, text, false);
            }, Qt::QueuedConnection);
        });

        if (ok) {
            presence.join(chat->getUserSlot(), name);
            updateHeader();
        }
        return ok;
    }

private:
    void updateHeader()
    {
        QString other = presence.otherName();
        bool online = !other.isEmpty();

        title->setText(online ? other : "Waiting...  |  في الانتظار");
        sub->setText(online ? "Online  |  متصل الآن"
                            : "No one is here yet  |  لسه محدش دخل");
        pic->setPixmap(avatar(online ? other : "?", 42));
    }

    void send()
    {
        QString text = input->text().trimmed();
        if (text.isEmpty()) return;

        if (text.toUtf8().size() >= MAX_TEXT_LEN) {
            QMessageBox::warning(this, "OS Chat", "Message is too long.\nالرسالة طويلة جدا.");
            return;
        }
        if (!chat->sendMessage(text.toStdString())) {
            QMessageBox::warning(this, "OS Chat", "Could not send.\nالرسالة متبعتتش.");
            return;
        }

        addMessage(name, text, true);
        input->clear();
    }

    void addMessage(const QString& sender, const QString& text, bool mine)
    {
        empty->hide();
        messages->addWidget(new Bubble(sender, text, mine));
    }

    QString name;
    std::unique_ptr<ChatManager> chat;
    QScrollArea* scroll;
    QVBoxLayout* messages;
    QLabel* empty;
    QLabel* pic;
    QLabel* title;
    QLabel* sub;
    QLineEdit* input;
    Presence presence;
};

// ---------- Name window (half the size of the chat window) ----------
QString askUserName()
{
    QDialog dialog;
    dialog.setWindowTitle("OS Chat");
    dialog.setFixedSize(340, 360);
    dialog.setStyleSheet("QDialog { background: #EEF0FA; }");

    auto* logo = new QLabel;
    logo->setPixmap(avatar("OS", 72));
    logo->setAlignment(Qt::AlignCenter);
    auto* title = new QLabel("Welcome  |  أهلا بيك");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("color: #231E4D; font-size: 20px; font-weight: bold;");
    auto* hint = new QLabel("اكتب اسمك علشان تدخل الشات");
    hint->setAlignment(Qt::AlignCenter);
    hint->setStyleSheet("color: #6B678F; font-size: 13px;");

    auto* field = new QLineEdit;
    field->setFixedHeight(46);
    field->setStyleSheet(FIELD_STYLE);
    field->setPlaceholderText("Your name  |  اسمك");
    field->setMaxLength(MAX_SENDER_LEN - 1);

    auto* join = new QPushButton("Join chat  |  دخول");
    join->setFixedHeight(46);
    join->setCursor(Qt::PointingHandCursor);
    join->setEnabled(false);
    join->setStyleSheet(
        "QPushButton { background: #6C4CF1; color: white; border: none; border-radius: 22px;"
        " font-size: 15px; font-weight: bold; }"
        "QPushButton:hover { background: #5B3BE0; }"
        "QPushButton:disabled { background: #BDB6E8; }");

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(30, 26, 30, 26);
    layout->setSpacing(10);
    layout->addWidget(logo);
    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addStretch();
    layout->addWidget(field);
    layout->addWidget(join);

    QObject::connect(field, &QLineEdit::textChanged, &dialog,
                     [join](const QString& t) { join->setEnabled(!t.trimmed().isEmpty()); });
    QObject::connect(join, &QPushButton::clicked, &dialog, &QDialog::accept);

    if (dialog.exec() != QDialog::Accepted) return QString();

    QString name = field->text().trimmed();
    while (name.toUtf8().size() >= MAX_SENDER_LEN) name.chop(1); // limit is in bytes
    return name;
}

// main.cpp calls this function
QWidget* createChatWindow(const QString& username)
{
    auto* window = new ChatWindow(username);
    if (!window->connectToChat()) {
        delete window;
        return nullptr;
    }
    return window;
}