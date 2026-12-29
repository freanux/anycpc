#include "DisassemblyModel.hpp"

#include <QBrush>
#include <QColor>
#include <QFont>

namespace {

QString hex16(word value)
{
    return QStringLiteral("%1").arg(value, 4, 16, QLatin1Char('0')).toUpper();
}

} // namespace

DisassemblyModel::DisassemblyModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int DisassemblyModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(lines.size());
}

int DisassemblyModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant DisassemblyModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(lines.size())) {
        return QVariant();
    }

    const DebuggerDisassemblyLine& line = lines[static_cast<size_t>(index.row())];

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case MarkerColumn: return QString();
            case AddressColumn: return hex16(line.address);
            case BytesColumn: return QString::fromStdString(line.hexcode).trimmed();
            case OpcodeColumn: return QString::fromStdString(line.opcode);
            case ParameterColumn: return QString::fromStdString(line.parameter);
            case AsciiColumn: return QString::fromStdString(line.remark);
            default: return QVariant();
        }
    }

    if (role == AddressRole) {
        return static_cast<unsigned int>(line.address);
    }

    if (role == CurrentPcRole) {
        return line.current_pc;
    }

    if (role == LogicalBreakpointRole) {
        return line.logical_breakpoint;
    }
    if (role == BreakpointRole) {
        return line.breakpoint;
    }

    if (role == WalkpointRole) {
        return line.walkpoint;
    }

    if (role == Qt::TextAlignmentRole && index.column() == MarkerColumn) {
        return Qt::AlignCenter;
    }

    if (role == Qt::BackgroundRole) {
        if (index.column() == MarkerColumn) {
            return QBrush(QColor(238, 238, 238));
        }
        if (line.current_pc) {
            return QBrush(QColor(255, 250, 205));
        }
    }

    if (role == Qt::ForegroundRole) {
        switch (index.column()) {
            case BytesColumn: return QBrush(QColor(115, 115, 115));
            case OpcodeColumn: return QBrush(QColor(0, 0, 210));
            case AsciiColumn: return QBrush(QColor(0, 135, 0));
            case AddressColumn:
            case ParameterColumn: return QBrush(QColor(0, 0, 0));
            default: return QVariant();
        }
    }

    if (role == Qt::FontRole && line.current_pc) {
        QFont font;
        font.setBold(true);
        return font;
    }

    return QVariant();
}

QVariant DisassemblyModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QVariant();
    }

    switch (section) {
        case MarkerColumn: return QString();
        case AddressColumn: return tr("Address");
        case BytesColumn: return tr("Bytes");
        case OpcodeColumn: return tr("Opcode");
        case ParameterColumn: return tr("Parameter");
        case AsciiColumn: return tr("ASCII");
        default: return QVariant();
    }
}

Qt::ItemFlags DisassemblyModel::flags(const QModelIndex& index) const
{
    return index.isValid() ? Qt::ItemIsEnabled : Qt::NoItemFlags;
}

void DisassemblyModel::set_lines(const std::vector<DebuggerDisassemblyLine>& new_lines)
{
    beginResetModel();
    lines = new_lines;
    endResetModel();
}

word DisassemblyModel::address_at(int row) const
{
    if (row < 0 || row >= static_cast<int>(lines.size())) {
        return 0;
    }
    return lines[static_cast<size_t>(row)].address;
}
