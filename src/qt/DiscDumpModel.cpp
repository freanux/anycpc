#include "DiscDumpModel.hpp"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QWidget>

namespace {

QString hex_value(unsigned int value, int digits)
{
    return QStringLiteral("%1").arg(value, digits, 16, QLatin1Char('0')).toUpper();
}

QString byte_values(const DebuggerDiscDumpLine& line)
{
    QString result;
    result.reserve(47);
    for (int index = 0; index < line.byte_count; ++index) {
        if (index != 0) {
            result += QLatin1Char(' ');
        }
        result += hex_value(line.bytes[static_cast<size_t>(index)], 2);
    }
    return result;
}

QString byte_data(const DebuggerDiscDumpLine& line)
{
    QString result;
    result.reserve(line.byte_count);
    for (int index = 0; index < line.byte_count; ++index) {
        const byte value = line.bytes[static_cast<size_t>(index)];
        result += value >= 32 && value <= 126
            ? QChar::fromLatin1(static_cast<char>(value))
            : QLatin1Char('.');
    }
    result += QChar(0x00a0);
    return result;
}

} // namespace

DiscDumpModel::DiscDumpModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int DiscDumpModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(lines.size());
}

int DiscDumpModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant DiscDumpModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(lines.size())) {
        return QVariant();
    }

    const DebuggerDiscDumpLine& line = lines[static_cast<size_t>(index.row())];
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case SectorColumn: return hex_value(line.sector_id, 2);
            case AddressColumn: return hex_value(line.address, 4);
            case BytesColumn: return byte_values(line);
            case DataColumn: return byte_data(line);
            default: return QVariant();
        }
    }

    if (role == Qt::ForegroundRole) {
        switch (index.column()) {
            case SectorColumn: return QBrush(QColor(135, 135, 135));
            case AddressColumn: return QBrush(QColor(0, 0, 0));
            case BytesColumn: return QBrush(QColor(115, 115, 115));
            case DataColumn: return QBrush(QColor(0, 135, 0));
            default: return QVariant();
        }
    }

    if (role == Qt::BackgroundRole && line.alternate_sector) {
        return QBrush(QColor(245, 245, 245));
    }

    if (role == Qt::FontRole && index.column() == SectorColumn) {
        const QWidget *owner = qobject_cast<const QWidget *>(parent());
        QFont font = owner ? owner->font() : QFont();
        font.setItalic(true);
        return font;
    }

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == SectorColumn) {
            return static_cast<int>(Qt::AlignHCenter | Qt::AlignVCenter);
        }
        if (index.column() == BytesColumn) {
            return static_cast<int>(Qt::AlignHCenter | Qt::AlignVCenter);
        }
        if (index.column() == DataColumn) {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
    }
    return QVariant();
}

Qt::ItemFlags DiscDumpModel::flags(const QModelIndex& index) const
{
    return index.isValid() ? Qt::ItemIsEnabled : Qt::NoItemFlags;
}

void DiscDumpModel::set_lines(const std::vector<DebuggerDiscDumpLine>& new_lines)
{
    beginResetModel();
    lines = new_lines;
    endResetModel();
}

int DiscDumpModel::byte_count_at(int row) const
{
    return row >= 0 && row < static_cast<int>(lines.size())
        ? lines[static_cast<size_t>(row)].byte_count : 0;
}

unsigned int DiscDumpModel::address_at(int row) const
{
    return row >= 0 && row < static_cast<int>(lines.size())
        ? lines[static_cast<size_t>(row)].address : 0;
}

byte DiscDumpModel::byte_at(int row, int byte_index) const
{
    return row >= 0 && row < static_cast<int>(lines.size()) &&
            byte_index >= 0 && byte_index < byte_count_at(row)
        ? lines[static_cast<size_t>(row)].bytes[static_cast<size_t>(byte_index)]
        : 0;
}

bool DiscDumpModel::locate_byte(
    unsigned int address, int& row, int& byte_index, byte& value) const
{
    for (int candidate_row = 0;
         candidate_row < static_cast<int>(lines.size()); ++candidate_row) {
        const DebuggerDiscDumpLine& line =
            lines[static_cast<size_t>(candidate_row)];
        if (address < line.address ||
            address >= line.address + static_cast<unsigned int>(line.byte_count)) {
            continue;
        }
        row = candidate_row;
        byte_index = static_cast<int>(address - line.address);
        value = byte_at(row, byte_index);
        return true;
    }
    return false;
}
