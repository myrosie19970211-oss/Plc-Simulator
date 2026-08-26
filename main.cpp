#include "mainwindow.h"

#include <QApplication>
#include <QFont>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("PlcSimulator"));
    app.setApplicationDisplayName(QStringLiteral("上下位机模拟软件"));

    const QIcon appIcon(QStringLiteral(":/app.png"));
    if (!appIcon.isNull()) {
        app.setWindowIcon(appIcon);
    }

    QFont font;
    font.setFamily(QStringLiteral("Microsoft YaHei"));
    font.setPixelSize(13);
    app.setFont(font);

    auto *window = new MainWindow;
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();

    return app.exec();
}
