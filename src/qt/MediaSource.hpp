#ifndef MEDIASOURCE_HPP
#define MEDIASOURCE_HPP

#include <string>

struct MediaSource {
    std::string filename;
    std::string archive_member;

    bool is_empty() const { return filename.empty(); }
    bool is_archive_member() const { return !archive_member.empty(); }
};

#endif // MEDIASOURCE_HPP
