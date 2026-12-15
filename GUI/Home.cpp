#include "Home.h"
#include "CommonUI.h"

namespace {

class ModeCard : public QPushButton
{
public:
    ModeCard(const QString& badgeText,
             const QColor& badgeStart,
             const QColor& badgeEnd,
             const QString& titleText,
             const QString& descText)
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(104);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setObjectName("modeCard");
        setStyleSheet(
            "#modeCard {"
            " background: white;"
            " border: 2px solid #DAD8EE;"
            " border-radius: 20px;"
            " text-align: left;"
            "}"
            "#modeCard:hover {"
            " border-color: #6C4CF1;"
            " background: #FAF9FF;"
            "}"
            "#modeCard:pressed {"
            " border-color: #5B3BE0;"
            " background: #F1EEFE;"
            "}");

        auto* icon = new QLabel;
        icon->setPixmap(ChatUI::avatar(badgeText, 50, badgeStart, badgeEnd));
        icon->setFixedSize(50, 50);
        icon->setStyleSheet("background: transparent; border: none;");
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);

        auto* title = new QLabel(titleText);
        title->setStyleSheet(
            "color: #231E4D; font-size: 16px; font-weight: bold;"
            " background: transparent; border: none;");
        title->setAttribute(Qt::WA_TransparentForMouseEvents);

        auto* desc = new QLabel(descText);
        desc->setWordWrap(true);
        desc->setStyleSheet(
            "color: #6B678F; font-size: 12px;"
            " background: transparent; border: none;");
        desc->setAttribute(Qt::WA_TransparentForMouseEvents);

        auto* textCol = new QVBoxLayout;
        textCol->setSpacing(4);
        textCol->addWidget(title);
        textCol->addWidget(desc);

        auto* arrow = new QLabel("›");
        arrow->setStyleSheet(
            "color: #6C4CF1; font-size: 26px; font-weight: bold;"
            " background: transparent; border: none;");
        arrow->setAlignment(Qt::AlignCenter);
        arrow->setAttribute(Qt::WA_TransparentForMouseEvents);

        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(18, 16, 18, 16);
        row->setSpacing(14);
        row->addWidget(icon);
        row->addLayout(textCol, 1);
        row->addWidget(arrow);
    }
};

class HomeWindow : public QWidget
{
public:
    HomeWindow(std::function<void()> onLocal, std::function<void()> onNetwork)
    {
        setWindowTitle("OS Chat");

        // Top hero header matching chat window header color (#231E4D)
        auto* hero = new QFrame;
        hero->setObjectName("hero");
        hero->setStyleSheet(
            "#hero { background: #231E4D; }"
            "QPushButton { color: white; background: rgba(255,255,255,25); border: none;"
            " border-radius: 17px; font-size: 16px; }"
            "QPushButton:hover { background: rgba(255,255,255,60); }");

        auto* full = ChatUI::makeHeaderButton("⛶", "Full screen / ملء الشاشة (F11)");
        auto* topActions = new QHBoxLayout;
        topActions->setContentsMargins(0, 0, 0, 0);
        topActions->addStretch();
        topActions->addWidget(full);

        auto* logo = new QLabel;
        logo->setPixmap(ChatUI::avatar("OS", 68));
        logo->setAlignment(Qt::AlignCenter);
        logo->setStyleSheet("background: transparent;");

        auto* heading = new QLabel("OS Chat  |  نظام المحادثة");
        heading->setAlignment(Qt::AlignCenter);
        heading->setStyleSheet(
            "color: white; font-size: 22px; font-weight: bold; background: transparent;");

        auto* subtitle = new QLabel("Choose a chat mode to get started\nاختر طريقة المحادثة للبدء");
        subtitle->setAlignment(Qt::AlignCenter);
        subtitle->setStyleSheet(
            "color: #B9B4E8; font-size: 13px; background: transparent;");

        auto* heroLayout = new QVBoxLayout(hero);
        heroLayout->setContentsMargins(20, 14, 20, 24);
        heroLayout->setSpacing(8);
        heroLayout->addLayout(topActions);
        heroLayout->addWidget(logo);
        heroLayout->addWidget(heading);
        heroLayout->addWidget(subtitle);

        // Main wallpaper body with centered mode cards
        auto* body = new ChatUI::Wallpaper;

        auto* localCard = new ModeCard(
            "LC", ChatUI::CORAL, ChatUI::PINK,
            "Local Chat (IPC)  |  شات محلي",
            "Same machine via Shared Memory & Message Queues (Max 2 users)\n"
            "محادثة محلية على نفس الجهاز عبر الذاكرة المشتركة");

        auto* networkCard = new ModeCard(
            "NW", ChatUI::VIOLET, ChatUI::BLUE,
            "Network Chat (TCP)  |  شات الشبكة",
            "Multi-client chat over TCP Sockets (Connect or Host a Server)\n"
            "محادثة جماعية عبر الشبكة (اتصال بسيرفر أو استضافة سيرفر)");

        auto* cardsWrap = new QWidget;
        cardsWrap->setMaximumWidth(620);
        cardsWrap->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        cardsWrap->setStyleSheet("background: transparent;");
        auto* cardsLayout = new QVBoxLayout(cardsWrap);
        cardsLayout->setContentsMargins(0, 0, 0, 0);
        cardsLayout->setSpacing(14);
        cardsLayout->addWidget(localCard);
        cardsLayout->addWidget(networkCard);

        auto* centerRow = new QHBoxLayout;
        centerRow->setContentsMargins(0, 0, 0, 0);
        centerRow->addStretch();
        centerRow->addWidget(cardsWrap, 1);
        centerRow->addStretch();

        auto* footer = new QLabel("OS Chat System · Local IPC & TCP Network");
        footer->setAlignment(Qt::AlignCenter);
        footer->setStyleSheet("color: #8A87A8; font-size: 12px; background: transparent;");

        auto* bodyLayout = new QVBoxLayout(body);
        bodyLayout->setContentsMargins(26, 26, 26, 20);
        bodyLayout->setSpacing(14);
        bodyLayout->addStretch();
        bodyLayout->addLayout(centerRow);
        bodyLayout->addStretch();
        bodyLayout->addWidget(footer);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        root->addWidget(hero);
        root->addWidget(body, 1);

        auto toggleFull = [this] { isFullScreen() ? showNormal() : showFullScreen(); };
        connect(full, &QPushButton::clicked, this, toggleFull);
        connect(new QShortcut(QKeySequence(Qt::Key_F11), this), &QShortcut::activated,
                this, toggleFull);
        connect(localCard, &QPushButton::clicked, this, [cb = std::move(onLocal)] {
            if (cb) cb();
        });
        connect(networkCard, &QPushButton::clicked, this, [cb = std::move(onNetwork)] {
            if (cb) cb();
        });

        setMinimumSize(440, 480);
        resize(540, 560);
        ChatUI::centerOnScreen(this);
    }
};

} // namespace

QWidget* createHomeWindow(std::function<void()> onLocalSelected,
                          std::function<void()> onNetworkSelected)
{
    return new HomeWindow(std::move(onLocalSelected), std::move(onNetworkSelected));
}
