#include "AnyCPCVersion.hpp"
#include "MainWindow.hpp"

#include <QApplication>

#include <QCommandLineParser>
#include <QIcon>

#include <cstdio>
#include <exception>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("AnyCPC"));
    QCoreApplication::setApplicationName(QStringLiteral("AnyCPC"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(AnyCPCVersion));
    QGuiApplication::setDesktopFileName(QStringLiteral("anycpc"));

    QCommandLineParser parser;
    parser.process(a);

    try {
        QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("anycpc")));
        MainWindow w;
        w.show();
        return QApplication::exec();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
