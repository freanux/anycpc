#ifndef DISASSEMBLYMODEL_HPP
#define DISASSEMBLYMODEL_HPP

#include <QAbstractTableModel>

#include "DebuggerSnapshot.hpp"

#include <vector>

class DisassemblyModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        MarkerColumn,
        AddressColumn,
        BytesColumn,
        OpcodeColumn,
        ParameterColumn,
        AsciiColumn,
        ColumnCount
    };

    enum DataRole {
        AddressRole = Qt::UserRole,
        CurrentPcRole,
        BreakpointRole,
        WalkpointRole,
        LogicalBreakpointRole
    };

    explicit DisassemblyModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    void set_lines(const std::vector<DebuggerDisassemblyLine>& lines);
    word address_at(int row) const;

private:
    std::vector<DebuggerDisassemblyLine> lines;
};

#endif // DISASSEMBLYMODEL_HPP
