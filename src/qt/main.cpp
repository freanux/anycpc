#include "AnyCPCVersion.hpp"
#include "MainWindow.hpp"

#include <QApplication>

#include <QCommandLineParser>
#include <QIcon>

#include <algorithm>
#include <cstdio>
#include <exception>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("AnyCPC"));
    QCoreApplication::setApplicationName(QStringLiteral("AnyCPC"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(AnyCPCVersion));
    QGuiApplication::setDesktopFileName(QStringLiteral("anycpc"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption gdb_port_option(QStringLiteral("gdb-port"),
        QStringLiteral("Listen for GDB on IPv4 loopback."), QStringLiteral("PORT"));
    parser.addOption(gdb_port_option);
    parser.process(a);

    uint16_t gdb_port = 0;
    if (parser.isSet(gdb_port_option)) {
        const auto value = parser.value(gdb_port_option);
        bool valid;
        const auto port = value.toUInt(&valid, 10);
        if (!valid || port == 0 || port > 65535 ||
            !std::all_of(value.begin(), value.end(), [](QChar c) { return c >= u'0' && c <= u'9'; })) {
            std::fprintf(stderr, "--gdb-port requires a port from 1 to 65535.\n");
            return 1;
        }
        gdb_port = static_cast<uint16_t>(port);
    }

    try {
        QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("anycpc")));
        MainWindow w;
        if (gdb_port) w.start_gdb_server(gdb_port);
        w.show();
        return QApplication::exec();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
