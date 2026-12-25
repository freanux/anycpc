#ifndef HEXINPUTDIALOG_HPP
#define HEXINPUTDIALOG_HPP

#include "Types.hpp"

#include <optional>
#include <QString>

class QWidget;

struct HexRange
{
    word from;
    word to;
};

std::optional<word> ask_hex_value(QWidget *parent,
                                  const QString& title,
                                  const QString& prompt,
                                  word initial_value);

std::optional<HexRange> ask_hex_value_range(QWidget *parent,
                                            const QString& title,
                                            const QString& from_prompt,
                                            const QString& to_prompt,
                                            word initial_from,
                                            word initial_to);

#endif // HEXINPUTDIALOG_HPP
