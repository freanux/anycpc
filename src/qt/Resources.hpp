#ifndef _RESOURCES_HPP_
#define _RESOURCES_HPP_

#include "Exception.hpp"
#include "MemoryReader.hpp"

#include <QByteArray>

#include <optional>
#include <string>
#include <vector>

class ResourcesException : public Exception {
public:
    ResourcesException(const char *msg) : Exception(msg) { }
    ResourcesException(const std::string& msg) : Exception(msg) { }
};

class Resources {
private:
    Resources(const Resources&);
    Resources& operator=(const Resources&);

public:
    Resources() = default;

    // A successful call replaces the previous reader and its data.
    DataReader& get_plain(const char *name);
    static const std::vector<std::string>& built_in_roms();

private:
    QByteArray bytes;
    std::optional<MemoryReader> reader;
};

#endif
