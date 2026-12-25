#include "StackModel.hpp"

#include <QBrush>
#include <QColor>
#include <QFont>

namespace {

QString hex16(word value)
{
    return QStringLiteral("%1").arg(value, 4, 16, QLatin1Char('0')).toUpper();
}

QChar data_character(byte value)
{
    return value >= 32 && value <= 126
        ? QChar::fromLatin1(static_cast<char>(value))
        : QLatin1Char('.');
}

QString word_data(word value)
{
    QString result;
    result.reserve(2);
    result += data_character(static_cast<byte>(value & 0xff));
    result += data_character(static_cast<byte>(value >> 8));
    return result;
}

} // namespace

StackModel::StackModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int StackModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(lines.size());
}

int StackModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant StackModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(lines.size())) {
        return QVariant();
    }

    const DebuggerStackLine& line = lines[static_cast<size_t>(index.row())];

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case AddressColumn: return hex16(line.address);
            case ValueColumn: return hex16(line.value);
            case DataColumn: return word_data(line.value);
            default: return QVariant();
        }
    }

    if (role == Qt::BackgroundRole && line.current_sp) {
        return QBrush(QColor(255, 250, 205));
    }

    if (role == Qt::ForegroundRole) {
        switch (index.column()) {
            case AddressColumn: return QBrush(QColor(0, 0, 0));
            case ValueColumn: return QBrush(QColor(0, 0, 210));
            case DataColumn: return QBrush(QColor(0, 135, 0));
            default: return QVariant();
        }
    }

    if (role == Qt::TextAlignmentRole) {
        switch (index.column()) {
            case ValueColumn:
                return static_cast<int>(Qt::AlignHCenter | Qt::AlignVCenter);
            case DataColumn:
                return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
            default: return QVariant();
        }
    }

    if (role == Qt::FontRole && line.current_sp) {
        QFont font;
        font.setBold(true);
        return font;
    }

    return QVariant();
}

Qt::ItemFlags StackModel::flags(const QModelIndex& index) const
{
    return index.isValid() ? Qt::ItemIsEnabled : Qt::NoItemFlags;
}

void StackModel::set_lines(const std::vector<DebuggerStackLine>& new_lines)
{
    beginResetModel();
    lines = new_lines;
    endResetModel();
}
