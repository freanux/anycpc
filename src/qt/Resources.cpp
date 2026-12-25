#include "Resources.hpp"

#include <QDir>
#include <QFile>

#include <algorithm>

DataReader& Resources::get_plain(const char *name) {
    QByteArray resource_name(name);
    resource_name.replace('\\', '/');
    QFile file(QStringLiteral(":/") + QString::fromUtf8(resource_name));
    if (!file.open(QIODevice::ReadOnly)) {
        throw ResourcesException("Cannot open embedded resource " + file.fileName().toStdString() +
                                 ": " + file.errorString().toStdString());
    }
    QByteArray contents = file.readAll();
    if (file.error() != QFileDevice::NoError || contents.size() != file.size()) {
        throw ResourcesException("Cannot read embedded resource " + file.fileName().toStdString());
    }
    bytes.swap(contents);
    return reader.emplace(resource_name.constData(), bytes.constData(), static_cast<size_t>(bytes.size()));
}

const std::vector<std::string>& Resources::built_in_roms() {
    static const auto roms = [] {
        const QDir directory(QStringLiteral(":/roms"));
        std::vector<std::string> names;
        for (const QString& name : directory.entryList(QDir::Files)) {
            if (name.endsWith(QStringLiteral(".rom"), Qt::CaseInsensitive)) {
                names.push_back("roms/" + name.toStdString());
            }
        }
        std::sort(names.begin(), names.end());
        return names;
    }();
    return roms;
}
