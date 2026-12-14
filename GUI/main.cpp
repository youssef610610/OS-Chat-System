#include <QApplication>
#include <QMessageBox>
#include <memory>

// Both functions are defined in local.cpp
QString askUserName();
QWidget* createChatWindow(const QString& username);

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    QString name = askUserName();
    if (name.isEmpty()) return 0;

    std::unique_ptr<QWidget> window(createChatWindow(name));
    if (!window) {
        QMessageBox::critical(nullptr, "OS Chat", "Could not join (max 2 users).");
        return 1;
    }

    window->show();
    return app.exec();
}