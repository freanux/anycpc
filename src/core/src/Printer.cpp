#include "Printer.hpp"

static const int PrinterOnline = 0x0;
static const int PrinterOffline = 0x40;

Printer::Printer()
    : digiblaster(false), printer_online(PrinterOffline), printer_value(0xff),
      f(nullptr)
{
    reset();
}

Printer::~Printer() {
    close_printer_file();
}

void Printer::set_digiblaster(bool state) {
    digiblaster = state;
}

bool Printer::get_digiblaster() const {
    return digiblaster;
}

void Printer::open_printer_file(const char *filename, bool append) {
    close_printer_file();
    f = fopen(filename, (append ? "ab" : "wb"));
    if (!f) {
        throw PrinterException("Cannot open file.");
    }
    this->filename = filename;
}

void Printer::flush_printer_file() {
    if (f && fflush(f) != 0) {
        throw PrinterException("Cannot flush file.");
    }
}

void Printer::close_printer_file() throw () {
    if (f) {
        fclose(f);
        f = nullptr;
    }
    filename.clear();
}

bool Printer::is_printer_file_open() const {
    return f != nullptr;
}

const std::string& Printer::get_printer_filename() const {
    return filename;
}

void Printer::set_printer_online(bool state) {
    printer_online = (state ? PrinterOnline : PrinterOffline);
}

bool Printer::get_printer_online() const {
    return (printer_online == PrinterOnline ? true : false);
}

void Printer::reset() {
    printer_value = 0xff;
}

void Printer::send_byte(byte value) {
    printer_value = value ^ 128;
    if (f && get_printer_online() && (value & 0x80)) {
        const byte output = value & 0x7f;
        fwrite(&output, 1, 1, f);
    }
}
