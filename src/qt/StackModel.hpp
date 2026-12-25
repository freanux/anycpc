#ifndef STACKMODEL_HPP
#define STACKMODEL_HPP

#include <QAbstractTableModel>

#include "DebuggerSnapshot.hpp"

#include <vector>

class StackModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        AddressColumn,
        ValueColumn,
        DataColumn,
        ColumnCount
    };

    explicit StackModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    void set_lines(const std::vector<DebuggerStackLine>& lines);

private:
    std::vector<DebuggerStackLine> lines;
};

#endif // STACKMODEL_HPP
