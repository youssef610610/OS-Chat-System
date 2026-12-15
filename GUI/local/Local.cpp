#include "Local.h"
#include "../CommonUI.h"

#include <cstring>
#include <memory>
#include "ChatManager.h"

namespace {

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
    SharedMemoryManager state{"/os_chat_shm"}; // created by ChatManager
    int slot = -1;
};

// ---------- Local IPC Chat Window ----------
class LocalChatWindow : public QWidget
{
public:
    LocalChatWindow(const QString& username, std::function<void()> backCallback)
        : name(username), onBack(std::move(backCallback))
    {
        setWindowTitle("OS Chat — Local");

        // Header
        auto* header = new QFrame;
        header->setObjectName("header");
        header->setStyleSheet(ChatUI::HEADER_STYLE);

        auto* top = new QHBoxLayout(header);
        top->setContentsMargins(16, 10, 16, 10);
        top->setSpacing(12);

        if (onBack) {
            auto* back = ChatUI::makeHeaderButton("←", "Back to Home / الرجوع للرئيسية");
            connect(back, &QPushButton::clicked, this, [this] {
                if (onBack) onBack();
            });
            top->addWidget(back);
        }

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

        auto* full = ChatUI::makeHeaderButton("⛶", "Full screen / ملء الشاشة (F11)");

        top->addWidget(pic);
        top->addLayout(titles);
        top->addStretch();
        top->addWidget(full);

        // Messages
        auto* wall = new ChatUI::Wallpaper;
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
        scroll->verticalScrollBar()->setStyleSheet(ChatUI::SCROLLBAR_STYLE);
        connect(scroll->verticalScrollBar(), &QScrollBar::rangeChanged, this,
                [this](int, int max) { scroll->verticalScrollBar()->setValue(max); });

        // Input bar
        auto* bar = new QFrame;
        bar->setObjectName("bar");
        bar->setStyleSheet("#bar { background: #E2E1F4; }");
        input = new QLineEdit;
        input->setFixedHeight(46);
        input->setStyleSheet(ChatUI::FIELD_STYLE);
        input->setPlaceholderText("Type a message  |  اكتب رسالة");
        auto* sendButton = new ChatUI::SendButton;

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
        ChatUI::centerOnScreen(this);
        input->setFocus();
    }

    ~LocalChatWindow() override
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
        pic->setPixmap(ChatUI::avatar(online ? other : "?", 42));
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
        messages->addWidget(new ChatUI::Bubble(sender, text, mine));
    }

    QString name;
    std::function<void()> onBack;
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

} // namespace

// ---------- Local name dialog ----------
QString askLocalUserName(QWidget* parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("OS Chat — Local");
    dialog.setFixedSize(360, 380);
    dialog.setStyleSheet("QDialog { background: #EEF0FA; }");

    auto* logo = new QLabel;
    logo->setPixmap(ChatUI::avatar("LC", 72, ChatUI::CORAL, ChatUI::PINK));
    logo->setAlignment(Qt::AlignCenter);

    auto* title = new QLabel("Local Chat  |  شات محلي");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("color: #231E4D; font-size: 20px; font-weight: bold;");

    auto* hint = new QLabel("اكتب اسمك علشان تدخل الشات المحلي");
    hint->setAlignment(Qt::AlignCenter);
    hint->setStyleSheet("color: #6B678F; font-size: 13px;");

    auto* field = new QLineEdit;
    field->setFixedHeight(46);
    field->setStyleSheet(ChatUI::FIELD_STYLE);
    field->setPlaceholderText("Your name  |  اسمك");
    field->setMaxLength(MAX_SENDER_LEN - 1);

    auto* join = new QPushButton("Join chat  |  دخول");
    join->setFixedHeight(46);
    join->setCursor(Qt::PointingHandCursor);
    join->setEnabled(false);
    join->setStyleSheet(ChatUI::PRIMARY_BUTTON_STYLE);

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
    QObject::connect(field, &QLineEdit::returnPressed, &dialog,
                     [join] { if (join->isEnabled()) join->click(); });
    QObject::connect(join, &QPushButton::clicked, &dialog, &QDialog::accept);

    field->setFocus();
    ChatUI::centerOnScreen(&dialog);
    if (dialog.exec() != QDialog::Accepted) return QString();

    QString name = field->text().trimmed();
    while (name.toUtf8().size() >= MAX_SENDER_LEN) name.chop(1); // limit is in bytes
    return name;
}

QWidget* createLocalChatWindow(const QString& username, std::function<void()> onBack)
{
    auto* window = new LocalChatWindow(username, std::move(onBack));
    if (!window->connectToChat()) {
        delete window;
        return nullptr;
    }
    return window;
}
