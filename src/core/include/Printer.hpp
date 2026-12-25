#ifndef _PRINTER_HPP_
#define _PRINTER_HPP_

#include "Types.hpp"
#include "Exception.hpp"

#include <cstdio>
#include <string>

class PrinterException : public Exception {
public:
    PrinterException(const char *msg) : Exception(msg) { }
    PrinterException(const std::string& msg) : Exception(msg) { }
};

class Printer {
    friend class PSG8912;

private:
    Printer(const Printer&);
    Printer& operator=(const Printer&);

public:
    Printer();
    ~Printer();

    void set_digiblaster(bool state);
    bool get_digiblaster() const;
    void open_printer_file(const char *filename, bool append);
    void flush_printer_file();
    void close_printer_file() throw ();
    bool is_printer_file_open() const;
    const std::string& get_printer_filename() const;
    void set_printer_online(bool state);
    bool get_printer_online() const;

protected:
    bool digiblaster;
    byte printer_online;
    byte printer_value;

    void reset();
    void send_byte(byte value);

private:
    FILE *f;
    std::string filename;
};

#endif
