#include "HexdumpModel.hpp"

#include <QBrush>
#include <QColor>

namespace {

QString hex16(word value)
{
    return QStringLiteral("%1").arg(value, 4, 16, QLatin1Char('0')).toUpper();
}

QString byte_values(const std::array<byte, 16>& bytes)
{
    QString result;
    result.reserve(47);
    for (size_t index = 0; index < bytes.size(); ++index) {
        if (index != 0) {
            result += QLatin1Char(' ');
        }
        result += QStringLiteral("%1").arg(bytes[index], 2, 16, QLatin1Char('0')).toUpper();
    }
    return result;
}

QString byte_data(const std::array<byte, 16>& bytes)
{
    QString result;
    result.reserve(16);
    for (byte value : bytes) {
        result += value >= 32 && value <= 126
            ? QChar::fromLatin1(static_cast<char>(value))
            : QLatin1Char('.');
    }
    result += QChar(0x00a0);
    return result;
}

} // namespace

HexdumpModel::HexdumpModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int HexdumpModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(lines.size());
}

int HexdumpModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant HexdumpModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(lines.size())) {
        return QVariant();
    }

    const DebuggerHexdumpLine& line = lines[static_cast<size_t>(index.row())];

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case AddressColumn: return hex16(line.address);
            case BytesColumn: return byte_values(line.bytes);
            case DataColumn: return byte_data(line.bytes);
            default: return QVariant();
        }
    }

    if (role == Qt::ForegroundRole) {
        switch (index.column()) {
            case AddressColumn: return QBrush(QColor(0, 0, 0));
            case BytesColumn: return QBrush(QColor(115, 115, 115));
            case DataColumn: return QBrush(QColor(0, 135, 0));
            default: return QVariant();
        }
    }

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == AddressColumn) {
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

Qt::ItemFlags HexdumpModel::flags(const QModelIndex& index) const
{
    return index.isValid() ? Qt::ItemIsEnabled : Qt::NoItemFlags;
}

void HexdumpModel::set_lines(const std::vector<DebuggerHexdumpLine>& new_lines)
{
    beginResetModel();
    lines = new_lines;
    endResetModel();
}

word HexdumpModel::address_at(int row) const
{
    return row >= 0 && row < static_cast<int>(lines.size())
        ? lines[static_cast<size_t>(row)].address : 0;
}

int HexdumpModel::byte_count_at(int row) const
{
    return row >= 0 && row < static_cast<int>(lines.size()) ? 16 : 0;
}

byte HexdumpModel::byte_at(int row, int byte_index) const
{
    return row >= 0 && row < static_cast<int>(lines.size()) &&
            byte_index >= 0 && byte_index < 16
        ? lines[static_cast<size_t>(row)].bytes[static_cast<size_t>(byte_index)]
        : 0;
}

bool HexdumpModel::locate_byte(
    unsigned int address, int& row, int& byte_index, byte& value) const
{
    for (int candidate_row = 0;
         candidate_row < static_cast<int>(lines.size()); ++candidate_row) {
        const word first = lines[static_cast<size_t>(candidate_row)].address;
        for (int candidate_byte = 0; candidate_byte < 16; ++candidate_byte) {
            if (static_cast<word>(first + candidate_byte) != address) continue;
            row = candidate_row;
            byte_index = candidate_byte;
            value = byte_at(row, byte_index);
            return true;
        }
    }
    return false;
}
