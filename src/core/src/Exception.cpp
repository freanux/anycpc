#include "Exception.hpp"

Exception::Exception(const char *msg) : msg(msg) { }

Exception::Exception(const std::string& msg) : msg(msg) { }

Exception::~Exception() throw () { }

const char *Exception::what() const throw () {
    return msg.c_str();
}
