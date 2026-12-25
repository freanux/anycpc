#ifndef MESSAGEBOXREQUEST_HPP
#define MESSAGEBOXREQUEST_HPP

#include <string>

enum class MessageBoxIcon {
    Information,
    Warning,
    Critical
};

struct MessageBoxRequest {
    MessageBoxIcon icon;
    std::string title;
    std::string message;
};

#endif // MESSAGEBOXREQUEST_HPP
