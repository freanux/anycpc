#include "HexdumpView.hpp"

#include "HexdumpModel.hpp"
#include "NoHoverItemDelegate.hpp"

#include <algorithm>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QContextMenuEvent>
#include <QMenu>
#include <QResizeEvent>
#include <QShowEvent>
#include <QWheelEvent>

HexdumpView::HexdumpView(QWidget *parent)
    : ByteDumpView(HexdumpModel::BytesColumn, HexdumpModel::DataColumn,
                   -1, parent)
    , last_visible_line_count(0)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::NoSelection);
    setShowGrid(false);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTextElideMode(Qt::ElideNone);
    horizontalHeader()->setVisible(false);
    verticalHeader()->setVisible(false);
    verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 6);
    setItemDelegate(new NoHoverItemDelegate(this));
}

void HexdumpView::setModel(QAbstractItemModel *new_model)
{
    ByteDumpView::setModel(new_model);

    horizontalHeader()->setStretchLastSection(false);
    horizontalHeader()->setSectionResizeMode(HexdumpModel::AddressColumn, QHeaderView::Fixed);
    horizontalHeader()->setSectionResizeMode(HexdumpModel::BytesColumn, QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(HexdumpModel::DataColumn, QHeaderView::Fixed);
    horizontalHeader()->resizeSection(
        HexdumpModel::AddressColumn,
        fontMetrics().horizontalAdvance(QStringLiteral("0000")) + 12);
    horizontalHeader()->resizeSection(
        HexdumpModel::DataColumn,
        fontMetrics().horizontalAdvance(QLatin1Char('0')) * 17 + 16);
}

int HexdumpView::byte_count_at_row(int row) const
{
    const auto *dump_model = qobject_cast<const HexdumpModel *>(model());
    return dump_model ? dump_model->byte_count_at(row) : 0;
}

unsigned int HexdumpView::byte_address_at(int row, int byte_index) const
{
    const auto *dump_model = qobject_cast<const HexdumpModel *>(model());
    return dump_model
        ? static_cast<word>(dump_model->address_at(row) + byte_index) : 0;
}

bool HexdumpView::locate_byte(
    unsigned int address, int& row, int& byte_index, byte& value) const
{
    const auto *dump_model = qobject_cast<const HexdumpModel *>(model());
    return dump_model &&
        dump_model->locate_byte(address, row, byte_index, value);
}

void HexdumpView::wheelEvent(QWheelEvent *event)
{
    const int delta = event->angleDelta().y();
    if (delta != 0) {
        constexpr int WheelScrollLines = 3;
        emit scroll_lines_requested(delta > 0 ? -WheelScrollLines : WheelScrollLines);
        event->accept();
        return;
    }
    QTableView::wheelEvent(event);
}

void HexdumpView::resizeEvent(QResizeEvent *event)
{
    QTableView::resizeEvent(event);
    update_visible_line_count();
}

void HexdumpView::showEvent(QShowEvent *event)
{
    QTableView::showEvent(event);
    update_visible_line_count();
}

void HexdumpView::contextMenuEvent(QContextMenuEvent *event)
{
    const QModelIndex index = indexAt(event->pos());
    const auto *hexdump_model = qobject_cast<const HexdumpModel *>(model());
    const word address = index.isValid() && hexdump_model
        ? hexdump_model->address_at(index.row()) : 0;

    QMenu menu(this);
    QAction *find_memory = menu.addAction(tr("Find in memory..."));
    QAction *goto_address = menu.addAction(tr("Go to address..."));
    menu.addSeparator();
    QAction *save_memory = menu.addAction(tr("Save binary file from memory..."));
    QAction *load_memory = menu.addAction(tr("Load binary file into memory..."));

    QAction *selected = menu.exec(event->globalPos());
    if (selected == find_memory) {
        emit find_memory_requested(address);
    } else if (selected == goto_address) {
        emit goto_address_requested(address);
    } else if (selected == save_memory) {
        emit save_memory_requested(address);
    } else if (selected == load_memory) {
        emit load_memory_requested(address);
    }
}

void HexdumpView::update_visible_line_count()
{
    const int row_height = verticalHeader()->defaultSectionSize();
    const int viewport_height = viewport()->height();
    const int line_count = row_height > 0
        ? std::max(1, (viewport_height + row_height - 1) / row_height)
        : 1;
    if (line_count != last_visible_line_count) {
        last_visible_line_count = line_count;
        emit visible_line_count_changed(line_count);
    }
}
