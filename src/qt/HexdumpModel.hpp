#ifndef HEXDUMPMODEL_HPP
#define HEXDUMPMODEL_HPP

#include <QAbstractTableModel>

#include "DebuggerSnapshot.hpp"

#include <vector>

class HexdumpModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        AddressColumn,
        BytesColumn,
        DataColumn,
        ColumnCount
    };

    explicit HexdumpModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    void set_lines(const std::vector<DebuggerHexdumpLine>& lines);
    word address_at(int row) const;
    int byte_count_at(int row) const;
    byte byte_at(int row, int byte_index) const;
    bool locate_byte(unsigned int address, int& row, int& byte_index,
                     byte& value) const;

private:
    std::vector<DebuggerHexdumpLine> lines;
};

#endif // HEXDUMPMODEL_HPP
