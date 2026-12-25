#ifndef DISCDUMPMODEL_HPP
#define DISCDUMPMODEL_HPP

#include <QAbstractTableModel>

#include "DebuggerSnapshot.hpp"

#include <vector>

class DiscDumpModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        SectorColumn,
        AddressColumn,
        BytesColumn,
        DataColumn,
        ColumnCount
    };

    explicit DiscDumpModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    void set_lines(const std::vector<DebuggerDiscDumpLine>& lines);
    int byte_count_at(int row) const;
    unsigned int address_at(int row) const;
    byte byte_at(int row, int byte_index) const;
    bool locate_byte(unsigned int address, int& row, int& byte_index,
                     byte& value) const;

private:
    std::vector<DebuggerDiscDumpLine> lines;
};

#endif // DISCDUMPMODEL_HPP
