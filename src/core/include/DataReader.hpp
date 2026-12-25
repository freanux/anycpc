#ifndef _DATA_HPP_
#define _DATA_HPP_

#include <string>

class DataReader {
private:
    DataReader(const DataReader&);
    DataReader& operator=(const DataReader&);

public:
    DataReader();
    DataReader(const char *filename);

    void set_filename(const char *filename);
    const char *get_filename() const;

    virtual size_t get_size() const = 0;
    virtual void reset() const = 0;
    virtual void set(size_t pos) const = 0;
    virtual size_t read(void *into, size_t sz) const = 0;

private:
    std::string filename;
};

#endif