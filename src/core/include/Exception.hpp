#ifndef _EXCEPTION_HPP_
#define _EXCEPTION_HPP_

#include <exception>
#include <string>

class Exception : public std::exception {
public:
    Exception(const char *msg);
    Exception(const std::string& msg);
    virtual ~Exception() throw ();

    virtual const char *what() const throw ();

private:
    std::string msg;
};

#endif