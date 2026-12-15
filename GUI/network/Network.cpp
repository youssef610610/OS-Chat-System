#include "Network.h"
#include "../CommonUI.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include "TcpClient.h"
#include "TcpServer.h"

namespace {

QString detectLanIp()
{
    struct ifaddrs* ifaddr = nullptr;
    if (getifaddrs(&ifaddr) != 0 || !ifaddr) {
        return "127.0.0.1";
    }

    QString preferred;
    QString fallback;

    for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        if (!(ifa->ifa_flags & IFF_UP) || (ifa->ifa_flags & IFF_LOOPBACK)) continue;

        char ip[INET_ADDRSTRLEN] = {};
        auto* sin = reinterpret_cast<sockaddr_in*>(ifa->ifa_addr);
        if (!inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip))) continue;

        QString addr = QString::fromLatin1(ip);
        QString ifName = QString::fromLatin1(ifa->ifa_name);
        if (ifName.startsWith("wl") || ifName.startsWith("en") || ifName.startsWith("eth")) {
            preferred = addr;
            break;
        }
        if (fallback.isEmpty()) {
            fallback = addr;
        }
    }

    freeifaddrs(ifaddr);
    if (!preferred.isEmpty()) return preferred;
    if (!fallback.isEmpty()) return fallback;
    return "127.0.0.1";
}

bool isValidNetworkName(const QString& name)
{
    QByteArray utf8 = name.toUtf8();
    if (utf8.isEmpty() || static_cast<size_t>(utf8.size()) > TcpServer::MAX_NAME) {
        return false;
    }

    for (char ch : utf8) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (c <= ' ' || c == 127 || c == '[' || c == ']') {
            return false;
        }
    }
    return true;
}

QStringList splitNonEmptyWords(const QString& text)
{
    QStringList result;
    const QStringList parts = text.split(' ');
    for (const QString& part : parts) {
        QString trimmed = part.trimmed();
        if (!trimmed.isEmpty()) {
            result.append(trimmed);
        }
    }
    return result;
}

void clearLayout(QLayout* layout)
{
    if (!layout) return;
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }
}

// ---------- Network TCP Chat Window ----------
class NetworkChatWindow : public QWidget
{
public:
    NetworkChatWindow(const NetworkConfig& cfg, std::function<void()> backCallback)
        : config(cfg),
          onBack(std::move(backCallback)),
          initialRenamePending(!cfg.username.isEmpty())
    {
        setWindowTitle(config.hostServer ? "OS Chat — Network (Host)"
                                         : "OS Chat — Network");

        // ---------- Header ----------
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

        auto* pic = new QLabel;
        pic->setPixmap(ChatUI::avatar("NW", 42, ChatUI::VIOLET, ChatUI::BLUE));

        title = new QLabel(config.hostServer ? "Network Chat  ·  Host"
                                             : "Network Chat");
        title->setTextFormat(Qt::PlainText);
        title->setStyleSheet("font-size: 16px; font-weight: bold;");

        sub = new QLabel;
        sub->setTextFormat(Qt::RichText);
        sub->setStyleSheet("font-size: 12px; color: #B9B4E8;");

        auto* titles = new QVBoxLayout;
        titles->setSpacing(2);
        titles->addWidget(title);
        titles->addWidget(sub);

        onlinePill = new QPushButton("● 0 Online");
        onlinePill->setFixedHeight(34);
        onlinePill->setCursor(Qt::PointingHandCursor);
        onlinePill->setFocusPolicy(Qt::NoFocus);
        onlinePill->setToolTip("Toggle online users panel / عرض أو إخفاء المتصلين");
        onlinePill->setStyleSheet(
            "QPushButton { color: white; background: rgba(255,255,255,30); border: none;"
            " border-radius: 17px; padding: 0 14px; font-size: 12px; font-weight: bold; }"
            "QPushButton:hover { background: rgba(255,255,255,58); }"
            "QPushButton:pressed { background: rgba(255,255,255,82); }");

        auto* full = ChatUI::makeHeaderButton("⛶", "Full screen / ملء الشاشة (F11)");

        top->addWidget(pic);
        top->addLayout(titles, 1);
        top->addWidget(onlinePill);
        top->addWidget(full);

        // ---------- Messages area ----------
        auto* wall = new ChatUI::Wallpaper;
        messages = new QVBoxLayout;
        messages->setSpacing(8);

        empty = new QLabel("No messages yet. Say hello!\nلسه مفيش رسايل، قول أهلا!");
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet("background: white; color: #6B678F; border: 1px solid #DFDCF2;"
                             " border-radius: 14px; padding: 14px 20px; font-size: 13px;");
        messages->addWidget(empty, 0, Qt::AlignHCenter);

        auto* page = new QVBoxLayout(wall);
        page->setContentsMargins(20, 16, 20, 16);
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

        // ---------- Disconnected banner (shown only when offline) ----------
        disconnectBanner = new QFrame;
        disconnectBanner->setObjectName("disconnectBanner");
        disconnectBanner->setStyleSheet(
            "#disconnectBanner { background: #FFF1EE; border-top: 1px solid #FFD2C8; }");
        disconnectBanner->hide();

        disconnectLabel = new QLabel("Disconnected from server  |  انقطع الاتصال بالسيرفر");
        disconnectLabel->setStyleSheet("color: #B93222; font-size: 12px; font-weight: bold;"
                                       " background: transparent;");

        reconnectBtn = new QPushButton("Reconnect  |  إعادة الاتصال");
        reconnectBtn->setFixedHeight(32);
        reconnectBtn->setCursor(Qt::PointingHandCursor);
        reconnectBtn->setStyleSheet(
            "QPushButton { background: #FF7A59; color: white; border: none; border-radius: 16px;"
            " padding: 0 14px; font-size: 12px; font-weight: bold; }"
            "QPushButton:hover { background: #E96847; }");

        auto* bannerRow = new QHBoxLayout(disconnectBanner);
        bannerRow->setContentsMargins(16, 8, 16, 8);
        bannerRow->setSpacing(10);
        bannerRow->addWidget(disconnectLabel, 1);
        bannerRow->addWidget(reconnectBtn);

        // ---------- Input bar ----------
        auto* bar = new QFrame;
        bar->setObjectName("bar");
        bar->setStyleSheet("#bar { background: #E2E1F4; }");

        input = new QLineEdit;
        input->setFixedHeight(46);
        input->setStyleSheet(ChatUI::FIELD_STYLE);
        input->setPlaceholderText("Type a message  |  اكتب رسالة");

        sendButton = new ChatUI::SendButton;

        auto* bottom = new QHBoxLayout(bar);
        bottom->setContentsMargins(12, 10, 12, 10);
        bottom->setSpacing(10);
        bottom->addWidget(input);
        bottom->addWidget(sendButton);

        auto* chatCol = new QVBoxLayout;
        chatCol->setContentsMargins(0, 0, 0, 0);
        chatCol->setSpacing(0);
        chatCol->addWidget(scroll, 1);
        chatCol->addWidget(disconnectBanner);
        chatCol->addWidget(bar);

        // ---------- Right Sidebar (Room info + Online users + Rename) ----------
        sidebar = new QFrame;
        sidebar->setObjectName("sidebar");
        sidebar->setFixedWidth(235);
        sidebar->setStyleSheet(
            "#sidebar { background: #F7F7FC; border-left: 1px solid #DFDCF2; }");

        auto* roomCard = new QFrame;
        roomCard->setObjectName("roomCard");
        roomCard->setStyleSheet(
            "#roomCard { background: white; border: 1px solid #E3E1F2; border-radius: 14px; }");

        auto* roleTag = new QLabel(config.hostServer ? "HOSTING SERVER" : "TCP CLIENT");
        roleTag->setStyleSheet(
            config.hostServer
                ? "background: #ECE8FE; color: #6C4CF1; border-radius: 8px;"
                  " padding: 3px 8px; font-size: 10px; font-weight: bold;"
                : "background: #E8F1FF; color: #3D7BFF; border-radius: 8px;"
                  " padding: 3px 8px; font-size: 10px; font-weight: bold;");

        displayEndpoint = config.hostServer
                              ? QString("%1:%2").arg(detectLanIp()).arg(config.port)
                              : QString("%1:%2").arg(config.ip).arg(config.port);

        auto* endpointLabel = new QLabel(displayEndpoint);
        endpointLabel->setTextFormat(Qt::PlainText);
        endpointLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        endpointLabel->setStyleSheet("color: #231E4D; font-size: 13px; font-weight: bold;"
                                     " background: transparent;");

        auto* roomCardLayout = new QVBoxLayout(roomCard);
        roomCardLayout->setContentsMargins(12, 10, 12, 10);
        roomCardLayout->setSpacing(6);
        roomCardLayout->addWidget(roleTag, 0, Qt::AlignLeft);
        roomCardLayout->addWidget(endpointLabel);

        if (config.hostServer) {
            auto* shareHint = new QLabel("Share this IP & Port with others\nشارك هذا العنوان مع الأجهزة الأخرى");
            shareHint->setWordWrap(true);
            shareHint->setStyleSheet("color: #6B678F; font-size: 10px; background: transparent;");
            roomCardLayout->addWidget(shareHint);
        }

        sidebarHeading = new QLabel("ONLINE USERS (0)");
        sidebarHeading->setStyleSheet(
            "color: #8A87A8; font-size: 11px; font-weight: bold; padding-left: 4px;"
            " background: transparent;");

        auto* usersContainer = new QWidget;
        usersContainer->setStyleSheet("background: transparent;");
        usersListLayout = new QVBoxLayout(usersContainer);
        usersListLayout->setContentsMargins(0, 0, 0, 0);
        usersListLayout->setSpacing(6);
        usersListLayout->addStretch();

        auto* usersScroll = new QScrollArea;
        usersScroll->setWidget(usersContainer);
        usersScroll->setWidgetResizable(true);
        usersScroll->setFrameShape(QFrame::NoFrame);
        usersScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        usersScroll->setStyleSheet("QScrollArea { background: transparent; }");
        usersScroll->verticalScrollBar()->setStyleSheet(ChatUI::SCROLLBAR_STYLE);

        renameBtn = new QPushButton("Change Name  |  تغيير الاسم");
        renameBtn->setFixedHeight(40);
        renameBtn->setCursor(Qt::PointingHandCursor);
        renameBtn->setStyleSheet(ChatUI::SECONDARY_BUTTON_STYLE);

        auto* sideLayout = new QVBoxLayout(sidebar);
        sideLayout->setContentsMargins(14, 14, 14, 14);
        sideLayout->setSpacing(12);
        sideLayout->addWidget(roomCard);
        sideLayout->addWidget(sidebarHeading);
        sideLayout->addWidget(usersScroll, 1);
        sideLayout->addWidget(renameBtn);

        // ---------- Combine chat column + sidebar ----------
        auto* bodyRow = new QHBoxLayout;
        bodyRow->setContentsMargins(0, 0, 0, 0);
        bodyRow->setSpacing(0);
        bodyRow->addLayout(chatCol, 1);
        bodyRow->addWidget(sidebar);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        root->addWidget(header);
        root->addLayout(bodyRow, 1);

        // ---------- Signals ----------
        auto toggleFull = [this] { isFullScreen() ? showNormal() : showFullScreen(); };
        connect(full, &QPushButton::clicked, this, toggleFull);
        connect(new QShortcut(QKeySequence(Qt::Key_F11), this), &QShortcut::activated,
                this, toggleFull);
        connect(onlinePill, &QPushButton::clicked, this, [this] {
            sidebar->setVisible(!sidebar->isVisible());
            if (sidebar->isVisible()) {
                requestSilentUsersRefresh();
            }
        });
        connect(sendButton, &QPushButton::clicked, this, [this] { send(); });
        connect(input, &QLineEdit::returnPressed, this, [this] { send(); });
        connect(renameBtn, &QPushButton::clicked, this, [this] { promptRename(); });
        connect(reconnectBtn, &QPushButton::clicked, this, [this] { attemptReconnect(); });

        updateHeader();

        setMinimumSize(520, 460);
        resize(860, 700);
        ChatUI::centerOnScreen(this);
        input->setFocus();
    }

    ~NetworkChatWindow() override
    {
        cleanup();
    }

    bool connectAndStart(QString* errorOut)
    {
        if (config.hostServer) {
            hostedServer = std::make_unique<TcpServer>();
            if (!hostedServer->start(config.port)) {
                hostedServer.reset();
                if (errorOut) {
                    *errorOut = QString("Could not start server on port %1 (port may be in use).\n"
                                        "تعذر تشغيل السيرفر على البورت %1.")
                                    .arg(config.port);
                }
                return false;
            }
            serverThread = std::thread([srv = hostedServer.get()] { srv->run(); });
        }

        client = std::make_unique<TcpClient>();
        auto connectError = std::make_shared<QString>();

        std::shared_ptr<std::atomic<bool>> aliveFlag = alive;
        client->setOnMessage([this, aliveFlag](const std::string& raw) {
            if (!aliveFlag->load()) return;
            QString line = QString::fromUtf8(raw.c_str(), static_cast<int>(raw.size()));
            QMetaObject::invokeMethod(this, [this, aliveFlag, line] {
                if (!aliveFlag->load()) return;
                handleServerLine(line);
            }, Qt::QueuedConnection);
        });

        client->setOnStatus([this, aliveFlag, connectError](const std::string& raw) {
            if (!aliveFlag->load()) return;
            QString status = QString::fromUtf8(raw.c_str(), static_cast<int>(raw.size()));
            if (!initialConnectDone.load()) {
                *connectError = status;
                return;
            }
            QMetaObject::invokeMethod(this, [this, aliveFlag, status] {
                if (!aliveFlag->load()) return;
                handleStatusUpdate(status);
            }, Qt::QueuedConnection);
        });

        QApplication::setOverrideCursor(Qt::WaitCursor);
        bool ok = client->connectToServer(config.ip.toStdString(), config.port);
        QApplication::restoreOverrideCursor();
        initialConnectDone.store(true);

        if (!ok) {
            cleanup();
            if (errorOut) {
                QString reason = connectError->isEmpty() ? "Connection failed" : *connectError;
                *errorOut = QString("Could not connect to %1:%2 (%3).\n"
                                    "تعذر الاتصال بالسيرفر.")
                                .arg(config.ip)
                                .arg(config.port)
                                .arg(reason);
            }
            return false;
        }

        connected = true;
        updateConnectionUi(true);

        if (!config.username.isEmpty() && isValidNetworkName(config.username)) {
            client->sendMessage("/name " + config.username.toStdString());
        }
        requestSilentUsersRefresh();
        return true;
    }

private:
    void cleanup()
    {
        alive->store(false);

        if (client) {
            client->disconnectFromServer();
            client->setOnMessage(nullptr);
            client->setOnStatus(nullptr);
            client.reset();
        }

        if (hostedServer) {
            hostedServer->stop();
        }
        if (serverThread.joinable()) {
            serverThread.join();
        }
        hostedServer.reset();
    }

    void updateHeader()
    {
        if (connected) {
            QString who = currentUsername.isEmpty() ? "Connecting..." : currentUsername;
            sub->setText(QString("<span style='color:#4ADE80;'>●</span>  %1  ·  %2")
                             .arg(who.toHtmlEscaped(), displayEndpoint.toHtmlEscaped()));
        } else {
            QString reason = lastStatus.isEmpty() ? "Offline" : lastStatus;
            sub->setText(QString("<span style='color:#FF7A59;'>●</span>  Disconnected  ·  %1")
                             .arg(reason.toHtmlEscaped()));
        }

        int count = onlineUsers.size();
        onlinePill->setText(connected
                                ? QString("● %1 Online").arg(count)
                                : "● Offline");
        sidebarHeading->setText(QString("ONLINE USERS (%1)").arg(count));
    }

    void rebuildUsersList()
    {
        clearLayout(usersListLayout);

        if (onlineUsers.isEmpty()) {
            auto* none = new QLabel(connected ? "Loading..." : "Not connected");
            none->setStyleSheet("color: #8A87A8; font-size: 12px; padding: 8px 4px;"
                                " background: transparent;");
            usersListLayout->addWidget(none);
            usersListLayout->addStretch();
            return;
        }

        for (const QString& user : onlineUsers) {
            bool isMe = (!currentUsername.isEmpty() && user == currentUsername);

            auto* rowWidget = new QFrame;
            rowWidget->setObjectName("userRow");
            rowWidget->setStyleSheet(
                isMe
                    ? "#userRow { background: #EFEBFD; border: 1px solid #D9D2FA;"
                      " border-radius: 12px; }"
                    : "#userRow { background: white; border: 1px solid #E7E5F4;"
                      " border-radius: 12px; }");

            auto* miniPic = new QLabel;
            miniPic->setPixmap(ChatUI::avatar(
                user, 28,
                isMe ? ChatUI::VIOLET : ChatUI::CORAL,
                isMe ? ChatUI::BLUE : ChatUI::PINK));
            miniPic->setFixedSize(28, 28);
            miniPic->setStyleSheet("background: transparent;");

            auto* nameLbl = new QLabel(user);
            nameLbl->setTextFormat(Qt::PlainText);
            nameLbl->setStyleSheet("color: #231E4D; font-size: 13px; font-weight: bold;"
                                   " background: transparent;");

            auto* row = new QHBoxLayout(rowWidget);
            row->setContentsMargins(8, 6, 8, 6);
            row->setSpacing(8);
            row->addWidget(miniPic);
            row->addWidget(nameLbl, 1);

            if (isMe) {
                auto* youBadge = new QLabel("You");
                youBadge->setStyleSheet(
                    "background: #6C4CF1; color: white; border-radius: 8px;"
                    " padding: 2px 7px; font-size: 10px; font-weight: bold;");
                row->addWidget(youBadge);
            }

            usersListLayout->addWidget(rowWidget);
        }

        usersListLayout->addStretch();
    }

    void updateConnectionUi(bool isOnline, const QString& statusText = QString())
    {
        connected = isOnline;
        lastStatus = statusText;

        input->setEnabled(isOnline);
        sendButton->setEnabled(isOnline);
        renameBtn->setEnabled(isOnline);

        disconnectBanner->setVisible(!isOnline);
        reconnectBtn->setVisible(!isOnline && !config.hostServer);
        if (!isOnline) {
            disconnectLabel->setText(
                statusText.isEmpty()
                    ? "Disconnected from server  |  انقطع الاتصال بالسيرفر"
                    : QString("%1  |  انقطع الاتصال").arg(statusText));
        }

        updateHeader();
        rebuildUsersList();
    }

    void requestSilentUsersRefresh()
    {
        if (!connected || !client) return;
        ++silentUsersRequests;
        client->sendMessage("/users");
    }

    void promptRename()
    {
        if (!connected || !client) return;

        QDialog dialog(this);
        dialog.setWindowTitle("Change Username  |  تغيير الاسم");
        dialog.setFixedSize(360, 230);
        dialog.setStyleSheet("QDialog { background: #EEF0FA; }");

        auto* heading = new QLabel("Change Username  |  تغيير الاسم");
        heading->setStyleSheet("color: #231E4D; font-size: 16px; font-weight: bold;");

        auto* field = new QLineEdit(currentUsername);
        field->setFixedHeight(44);
        field->setStyleSheet(ChatUI::FIELD_STYLE);
        field->setPlaceholderText("1-20 chars, no spaces");
        field->setMaxLength(static_cast<int>(TcpServer::MAX_NAME));

        auto* errorLbl = new QLabel("1-20 characters, no spaces or [ ]");
        errorLbl->setStyleSheet("color: #6B678F; font-size: 12px; padding-left: 6px;");

        auto* saveBtn = new QPushButton("Save  |  حفظ");
        saveBtn->setFixedHeight(44);
        saveBtn->setCursor(Qt::PointingHandCursor);
        saveBtn->setStyleSheet(ChatUI::PRIMARY_BUTTON_STYLE);
        saveBtn->setEnabled(isValidNetworkName(field->text().trimmed()));

        auto* layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(24, 20, 24, 20);
        layout->setSpacing(10);
        layout->addWidget(heading);
        layout->addWidget(field);
        layout->addWidget(errorLbl);
        layout->addStretch();
        layout->addWidget(saveBtn);

        connect(field, &QLineEdit::textChanged, &dialog, [saveBtn, errorLbl](const QString& t) {
            QString trimmed = t.trimmed();
            bool valid = isValidNetworkName(trimmed);
            saveBtn->setEnabled(valid);
            errorLbl->setStyleSheet(valid || trimmed.isEmpty()
                                        ? "color: #6B678F; font-size: 12px; padding-left: 6px;"
                                        : "color: #C93B2B; font-size: 12px; padding-left: 6px;");
        });
        connect(field, &QLineEdit::returnPressed, &dialog, [saveBtn] {
            if (saveBtn->isEnabled()) saveBtn->click();
        });
        connect(saveBtn, &QPushButton::clicked, &dialog, &QDialog::accept);

        field->selectAll();
        field->setFocus();
        ChatUI::centerOnScreen(&dialog);

        if (dialog.exec() == QDialog::Accepted) {
            QString nextName = field->text().trimmed();
            if (isValidNetworkName(nextName)) {
                client->sendMessage("/name " + nextName.toStdString());
            }
        }
    }

    void attemptReconnect()
    {
        if (connected || !client || config.hostServer) return;

        client->disconnectFromServer();

        QApplication::setOverrideCursor(Qt::WaitCursor);
        bool ok = client->connectToServer(config.ip.toStdString(), config.port);
        QApplication::restoreOverrideCursor();

        if (!ok) {
            addNotice("Reconnect failed  |  فشل إعادة الاتصال", true);
            return;
        }

        QString desired = !currentUsername.isEmpty() ? currentUsername : config.username;
        initialRenamePending = !desired.isEmpty();
        assignedGuestName.clear();
        initialWelcomeShown = false;

        updateConnectionUi(true);

        if (!desired.isEmpty() && isValidNetworkName(desired)) {
            client->sendMessage("/name " + desired.toStdString());
        }
        requestSilentUsersRefresh();
    }

    void handleStatusUpdate(const QString& status)
    {
        if (status == "Connected to server") {
            updateConnectionUi(true);
            return;
        }

        bool isError = status.contains("error", Qt::CaseInsensitive) ||
                       status.contains("failed", Qt::CaseInsensitive) ||
                       status.contains("closed", Qt::CaseInsensitive) ||
                       status.contains("lost", Qt::CaseInsensitive);
        if (isError) {
            onlineUsers.clear();
            updateConnectionUi(false, status);
        }
    }

    void showInitialJoinedNotice()
    {
        if (initialWelcomeShown) return;
        initialWelcomeShown = true;

        QString who = currentUsername.isEmpty() ? assignedGuestName : currentUsername;
        QString msg = config.hostServer
                          ? QString("Server live on %1  ·  Joined as %2")
                                .arg(displayEndpoint, who)
                          : QString("Connected to %1 as %2")
                                .arg(displayEndpoint, who);
        addNotice(msg, false);
    }

    void handleServerLine(const QString& rawLine)
    {
        QString line = rawLine;
        if (line.endsWith('\r')) line.chop(1);
        if (line.isEmpty()) return;

        // Server system messages start with "* "
        if (line.startsWith("* ")) {
            QString body = line.mid(2);

            if (body.startsWith("Welcome ")) {
                int excl = body.indexOf('!');
                if (excl > 8) {
                    assignedGuestName = body.mid(8, excl - 8).trimmed();
                    if (currentUsername.isEmpty()) {
                        currentUsername = assignedGuestName;
                    }
                }
                updateHeader();
                if (!initialRenamePending) {
                    showInitialJoinedNotice();
                }
                return;
            }

            if (body.startsWith("You are now ")) {
                currentUsername = body.mid(12).trimmed();
                updateHeader();
                rebuildUsersList();

                if (initialRenamePending) {
                    initialRenamePending = false;
                    showInitialJoinedNotice();
                } else {
                    addNotice(body, false);
                }
                return;
            }

            if (body.startsWith("Users online:")) {
                onlineUsers = splitNonEmptyWords(body.mid(13));
                updateHeader();
                rebuildUsersList();

                if (silentUsersRequests > 0) {
                    --silentUsersRequests;
                } else {
                    addNotice(body, false);
                }
                return;
            }

            // Suppress our own initial "UserN joined" and "UserN is now <name>" noise
            if (!assignedGuestName.isEmpty() && body == assignedGuestName + " joined") {
                requestSilentUsersRefresh();
                return;
            }
            if (!assignedGuestName.isEmpty() &&
                body == assignedGuestName + " is now " + currentUsername) {
                assignedGuestName.clear();
                requestSilentUsersRefresh();
                return;
            }

            if (body.endsWith(" joined") || body.endsWith(" left") ||
                body.contains(" is now ")) {
                addNotice(body, false);
                requestSilentUsersRefresh();
                return;
            }

            if (initialRenamePending &&
                (body.startsWith("Invalid name") || body.startsWith("Name already taken"))) {
                initialRenamePending = false;
                showInitialJoinedNotice();
                addNotice(body, true);
                return;
            }

            bool isWarn = body.startsWith("Invalid name") ||
                          body.startsWith("Name already taken") ||
                          body.startsWith("Message too long") ||
                          body.startsWith("Server is shutting down");
            addNotice(body, isWarn);
            return;
        }

        // Chat broadcast format from TcpServer: "[<username>]: <message>"
        if (line.startsWith('[')) {
            int sep = line.indexOf("]: ");
            if (sep > 1) {
                QString sender = line.mid(1, sep - 1);
                QString text = line.mid(sep + 3);
                bool mine = (!currentUsername.isEmpty() && sender == currentUsername);
                addMessage(sender, text, mine);
                return;
            }
        }

        addNotice(line, false);
    }

    void send()
    {
        if (!connected || !client) return;

        QString text = input->text().trimmed();
        if (text.isEmpty()) return;

        if (static_cast<size_t>(text.toUtf8().size()) > TcpServer::MAX_LINE) {
            QMessageBox::warning(this, "OS Chat",
                                 "Message is too long.\nالرسالة طويلة جدا.");
            return;
        }

        if (!client->sendMessage(text.toStdString())) {
            updateConnectionUi(false, "Send failed");
            return;
        }

        // TcpServer echoes "[username]: message" to all clients including the sender.
        input->clear();
    }

    void addMessage(const QString& sender, const QString& text, bool mine)
    {
        empty->hide();
        messages->addWidget(new ChatUI::Bubble(sender, text, mine));
    }

    void addNotice(const QString& text, bool isWarning)
    {
        auto* pill = new ChatUI::SystemNotice(text, isWarning);
        if (empty->isVisible()) {
            int idx = messages->indexOf(empty);
            messages->insertWidget(idx >= 0 ? idx : 0, pill, 0, Qt::AlignHCenter);
        } else {
            messages->addWidget(pill, 0, Qt::AlignHCenter);
        }
    }

    NetworkConfig config;
    std::function<void()> onBack;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    std::atomic<bool> initialConnectDone{false};

    std::unique_ptr<TcpServer> hostedServer;
    std::thread serverThread;
    std::unique_ptr<TcpClient> client;

    bool connected = false;
    bool initialRenamePending = false;
    bool initialWelcomeShown = false;
    QString displayEndpoint;
    QString assignedGuestName;
    QString currentUsername;
    QString lastStatus;
    QStringList onlineUsers;
    int silentUsersRequests = 0;

    QScrollArea* scroll;
    QVBoxLayout* messages;
    QLabel* empty;
    QLabel* title;
    QLabel* sub;
    QPushButton* onlinePill;
    QFrame* sidebar;
    QLabel* sidebarHeading;
    QVBoxLayout* usersListLayout;
    QPushButton* renameBtn;
    QFrame* disconnectBanner;
    QLabel* disconnectLabel;
    QPushButton* reconnectBtn;
    QLineEdit* input;
    ChatUI::SendButton* sendButton;
};

} // namespace

// ---------- Network Connect / Host Dialog ----------
NetworkConfig askNetworkConfig(QWidget* parent)
{
    NetworkConfig result;
    const QString lanIp = detectLanIp();

    QDialog dialog(parent);
    dialog.setWindowTitle("OS Chat — Network");
    dialog.setMinimumWidth(460);
    dialog.setStyleSheet("QDialog { background: #EEF0FA; }");

    // Dark hero header matching Home & Chat windows
    auto* hero = new QFrame;
    hero->setObjectName("hero");
    hero->setStyleSheet("#hero { background: #231E4D; }");

    auto* logo = new QLabel;
    logo->setPixmap(ChatUI::avatar("NW", 54, ChatUI::VIOLET, ChatUI::BLUE));
    logo->setAlignment(Qt::AlignCenter);
    logo->setStyleSheet("background: transparent;");

    auto* title = new QLabel("Network Chat  |  شات الشبكة");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("color: white; font-size: 19px; font-weight: bold; background: transparent;");

    auto* hint = new QLabel("Connect to a server or host one on this machine");
    hint->setAlignment(Qt::AlignCenter);
    hint->setStyleSheet("color: #B9B4E8; font-size: 12px; background: transparent;");

    auto* heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(20, 18, 20, 16);
    heroLayout->setSpacing(6);
    heroLayout->addWidget(logo);
    heroLayout->addWidget(title);
    heroLayout->addWidget(hint);

    // Segmented mode toggle: Join Server vs Host Server
    auto* switcher = new QFrame;
    switcher->setObjectName("switcher");
    switcher->setFixedHeight(44);
    switcher->setStyleSheet(
        "#switcher { background: #DFDCF2; border-radius: 22px; }");

    const QString tabActiveStyle =
        "QPushButton { background: #6C4CF1; color: white; border: none;"
        " border-radius: 18px; font-size: 13px; font-weight: bold; }";
    const QString tabInactiveStyle =
        "QPushButton { background: transparent; color: #56517A; border: none;"
        " border-radius: 18px; font-size: 13px; font-weight: bold; }"
        "QPushButton:hover { color: #231E4D; }";

    auto* joinTab = new QPushButton("Join Server  |  اتصال");
    joinTab->setFixedHeight(36);
    joinTab->setCursor(Qt::PointingHandCursor);
    joinTab->setStyleSheet(tabActiveStyle);

    auto* hostTab = new QPushButton("Host Server  |  تشغيل سيرفر");
    hostTab->setFixedHeight(36);
    hostTab->setCursor(Qt::PointingHandCursor);
    hostTab->setStyleSheet(tabInactiveStyle);

    auto* switcherRow = new QHBoxLayout(switcher);
    switcherRow->setContentsMargins(4, 4, 4, 4);
    switcherRow->setSpacing(4);
    switcherRow->addWidget(joinTab, 1);
    switcherRow->addWidget(hostTab, 1);

    // White rounded form card
    auto* card = new QFrame;
    card->setObjectName("formCard");
    card->setStyleSheet(
        "#formCard { background: white; border: 1px solid #DFDCF2; border-radius: 18px; }");

    auto makeLabel = [](const QString& text) {
        auto* lbl = new QLabel(text);
        lbl->setStyleSheet(
            "color: #231E4D; font-size: 12px; font-weight: bold;"
            " padding-left: 6px; background: transparent;");
        return lbl;
    };

    auto* nameField = new QLineEdit;
    nameField->setFixedHeight(44);
    nameField->setStyleSheet(ChatUI::FIELD_STYLE);
    nameField->setPlaceholderText("Your name (no spaces)  |  اسمك");
    nameField->setMaxLength(static_cast<int>(TcpServer::MAX_NAME));

    auto* nameError = new QLabel("1-20 characters, no spaces or [ ]");
    nameError->setStyleSheet(
        "color: #6B678F; font-size: 11px; padding-left: 8px; background: transparent;");

    auto* ipLabel = makeLabel("Server IP  |  عنوان السيرفر");
    auto* ipField = new QLineEdit("127.0.0.1");
    ipField->setFixedHeight(44);
    ipField->setMinimumWidth(200);
    ipField->setStyleSheet(ChatUI::FIELD_STYLE);
    ipField->setPlaceholderText("127.0.0.1");

    auto* ipCol = new QVBoxLayout;
    ipCol->setContentsMargins(0, 0, 0, 0);
    ipCol->setSpacing(6);
    ipCol->addWidget(ipLabel);
    ipCol->addWidget(ipField);

    auto* portLabel = makeLabel("Port  |  البورت");
    auto* portField = new QLineEdit(QString::number(TcpServer::DEFAULT_PORT));
    portField->setFixedHeight(44);
    portField->setFixedWidth(130);
    portField->setStyleSheet(ChatUI::FIELD_STYLE);
    portField->setValidator(new QIntValidator(1, 65535, &dialog));
    portField->setPlaceholderText("5000");

    auto* portCol = new QVBoxLayout;
    portCol->setContentsMargins(0, 0, 0, 0);
    portCol->setSpacing(6);
    portCol->addWidget(portLabel);
    portCol->addWidget(portField);

    auto* endpointRow = new QHBoxLayout;
    endpointRow->setSpacing(12);
    endpointRow->addLayout(ipCol, 1);
    endpointRow->addLayout(portCol, 0);

    auto* hostNote = new QLabel(
        QString("Other devices on your Wi-Fi/LAN can connect to %1 using the port above.\n"
                "الأجهزة الأخرى على نفس الشبكة تتصل بالعنوان ده ونفس البورت.")
            .arg(lanIp));
    hostNote->setWordWrap(true);
    hostNote->setStyleSheet(
        "background: #F4F2FE; color: #5648A8; border: 1px solid #DFD9FC;"
        " border-radius: 12px; padding: 10px 12px; font-size: 11px;");
    hostNote->hide();

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(18, 16, 18, 16);
    cardLayout->setSpacing(10);
    cardLayout->addWidget(makeLabel("Username  |  اسم المستخدم"));
    cardLayout->addWidget(nameField);
    cardLayout->addWidget(nameError);
    cardLayout->addSpacing(4);
    cardLayout->addLayout(endpointRow);
    cardLayout->addWidget(hostNote);

    auto* joinBtn = new QPushButton("Connect  |  اتصال");
    joinBtn->setFixedHeight(46);
    joinBtn->setCursor(Qt::PointingHandCursor);
    joinBtn->setEnabled(false);
    joinBtn->setStyleSheet(ChatUI::PRIMARY_BUTTON_STYLE);

    auto* body = new QWidget;
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(24, 18, 24, 22);
    bodyLayout->setSpacing(14);
    bodyLayout->addWidget(switcher);
    bodyLayout->addWidget(card);
    bodyLayout->addWidget(joinBtn);

    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(hero);
    root->addWidget(body, 1);

    bool hostingMode = false;
    QString lastCustomIp = "127.0.0.1";

    auto validateForm = [&]() {
        QString name = nameField->text().trimmed();
        bool nameOk = isValidNetworkName(name);

        if (name.isEmpty()) {
            nameError->setText("1-20 characters, no spaces or [ ]");
            nameError->setStyleSheet(
                "color: #6B678F; font-size: 11px; padding-left: 8px; background: transparent;");
        } else if (!nameOk) {
            nameError->setText("Invalid name: avoid spaces and [ ] (max 20 bytes)");
            nameError->setStyleSheet(
                "color: #C93B2B; font-size: 11px; padding-left: 8px; background: transparent;");
        } else {
            nameError->setText("Valid username ✓");
            nameError->setStyleSheet(
                "color: #2E8B57; font-size: 11px; padding-left: 8px; background: transparent;");
        }

        bool ipOk = hostingMode || !ipField->text().trimmed().isEmpty();
        bool portConverted = false;
        int portVal = portField->text().trimmed().toInt(&portConverted);
        bool portOk = portConverted && portVal >= 1 && portVal <= 65535;

        joinBtn->setEnabled(nameOk && ipOk && portOk);
    };

    auto setMode = [&](bool host) {
        if (host && !hostingMode) {
            lastCustomIp = ipField->text().trimmed();
        }
        hostingMode = host;
        joinTab->setStyleSheet(host ? tabInactiveStyle : tabActiveStyle);
        hostTab->setStyleSheet(host ? tabActiveStyle : tabInactiveStyle);

        if (host) {
            ipLabel->setText("Your LAN IP  |  عنوان جهازك");
            ipField->setText(lanIp);
            ipField->setReadOnly(true);
            hostNote->setVisible(true);
            joinBtn->setText("Start Server & Join  |  تشغيل ودخول");
        } else {
            ipLabel->setText("Server IP  |  عنوان السيرفر");
            ipField->setReadOnly(false);
            ipField->setText(lastCustomIp.isEmpty() ? "127.0.0.1" : lastCustomIp);
            hostNote->setVisible(false);
            joinBtn->setText("Connect  |  اتصال");
        }
        validateForm();
        dialog.adjustSize();
    };

    QObject::connect(joinTab, &QPushButton::clicked, &dialog, [&] { setMode(false); });
    QObject::connect(hostTab, &QPushButton::clicked, &dialog, [&] { setMode(true); });
    QObject::connect(nameField, &QLineEdit::textChanged, &dialog, validateForm);
    QObject::connect(ipField, &QLineEdit::textChanged, &dialog, validateForm);
    QObject::connect(portField, &QLineEdit::textChanged, &dialog, validateForm);

    auto acceptIfValid = [joinBtn] {
        if (joinBtn->isEnabled()) joinBtn->click();
    };
    QObject::connect(nameField, &QLineEdit::returnPressed, &dialog, acceptIfValid);
    QObject::connect(ipField, &QLineEdit::returnPressed, &dialog, acceptIfValid);
    QObject::connect(portField, &QLineEdit::returnPressed, &dialog, acceptIfValid);
    QObject::connect(joinBtn, &QPushButton::clicked, &dialog, &QDialog::accept);

    validateForm();
    dialog.adjustSize();
    nameField->setFocus();
    ChatUI::centerOnScreen(&dialog);

    if (dialog.exec() != QDialog::Accepted) return result;

    result.username = nameField->text().trimmed();
    result.hostServer = hostingMode;
    result.ip = hostingMode ? "127.0.0.1" : ipField->text().trimmed();
    result.port = portField->text().trimmed().toInt();
    result.accepted = true;
    return result;
}

QWidget* createNetworkChatWindow(const NetworkConfig& config,
                                 std::function<void()> onBack,
                                 QString* errorOut)
{
    auto* window = new NetworkChatWindow(config, std::move(onBack));
    if (!window->connectAndStart(errorOut)) {
        delete window;
        return nullptr;
    }
    return window;
}
