#include "DataReader.hpp"

DataReader::DataReader() : filename() { }

DataReader::DataReader(const char *filename) : filename(filename) { }

void DataReader::set_filename(const char *filename) {
    this->filename.assign(filename);
}

const char *DataReader::get_filename() const {
    return filename.c_str();
}
