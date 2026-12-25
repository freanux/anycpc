#ifndef _FILEREADER_HPP_
#define _FILEREADER_HPP_

#include "DataReader.hpp"
#include "Exception.hpp"

class FileReaderException : public Exception {
public:
    FileReaderException(const char *msg) : Exception(msg) { }
    FileReaderException(const std::string& msg) : Exception(msg) { }
};

class FileReader : public DataReader {
private:
    // copy constructor is needed for temporary in c++98 -> FileReader(const FileReader&);
    FileReader& operator=(const FileReader&);

public:
    FileReader(const char *filename);
    virtual ~FileReader();

    // DataReader
    virtual size_t get_size() const;
    virtual void reset() const;
    virtual void set(size_t pos) const;
    virtual size_t read(void *into, size_t sz) const;

private:
    FILE *f;
    size_t size;
};

#endif
