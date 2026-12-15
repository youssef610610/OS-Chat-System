#include <QApplication>
#include <QMessageBox>
#include <QTimer>

#include <csignal>
#include <memory>

#include "CommonUI.h"
#include "Home.h"
#include "local/Local.h"
#include "network/Network.h"

int main(int argc, char* argv[])
{
    std::signal(SIGPIPE, SIG_IGN);

    QApplication app(argc, argv);

    std::unique_ptr<QWidget> home;
    std::unique_ptr<QWidget> activeChat;

    auto returnToHome = [&]() {
        QTimer::singleShot(0, home.get(), [&]() {
            // Show Home BEFORE destroying the active chat window so
            // quitOnLastWindowClosed does not exit the application.
            home->show();
            home->raise();
            home->activateWindow();
            activeChat.reset();
        });
    };

    auto openLocal = [&]() {
        QString name = askLocalUserName(home.get());
        if (name.isEmpty()) return;

        QWidget* window = createLocalChatWindow(name, returnToHome);
        if (!window) {
            QMessageBox::critical(
                home.get(),
                "OS Chat — Local",
                "Could not join local chat (max 2 users).\nتعذر الدخول للشات المحلي (الحد الأقصى مستخدمين).");
            return;
        }

        activeChat.reset(window);
        home->hide();
        ChatUI::centerOnScreen(activeChat.get());
        activeChat->show();
    };

    auto openNetwork = [&]() {
        NetworkConfig config = askNetworkConfig(home.get());
        if (!config.accepted) return;

        QString error;
        QWidget* window = createNetworkChatWindow(config, returnToHome, &error);
        if (!window) {
            QMessageBox::critical(
                home.get(),
                "OS Chat — Network",
                error.isEmpty()
                    ? "Could not connect to server.\nتعذر الاتصال بالسيرفر."
                    : error);
            return;
        }

        activeChat.reset(window);
        home->hide();
        ChatUI::centerOnScreen(activeChat.get());
        activeChat->show();
    };

    home.reset(createHomeWindow(openLocal, openNetwork));
    ChatUI::centerOnScreen(home.get());
    home->show();

    int rc = app.exec();
    activeChat.reset();
    home.reset();
    return rc;
}
