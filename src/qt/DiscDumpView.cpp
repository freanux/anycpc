#include "DiscDumpView.hpp"

#include "DiscDumpModel.hpp"
#include "NoHoverItemDelegate.hpp"

#include <algorithm>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QResizeEvent>
#include <QShowEvent>
#include <QWheelEvent>

DiscDumpView::DiscDumpView(QWidget *parent)
    : ByteDumpView(DiscDumpModel::BytesColumn, DiscDumpModel::DataColumn,
                   0, parent)
    , last_visible_line_count(0)
    , last_fully_visible_line_count(0)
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

void DiscDumpView::setModel(QAbstractItemModel *new_model)
{
    ByteDumpView::setModel(new_model);
    horizontalHeader()->setStretchLastSection(false);
    horizontalHeader()->setSectionResizeMode(DiscDumpModel::SectorColumn, QHeaderView::Fixed);
    horizontalHeader()->setSectionResizeMode(DiscDumpModel::AddressColumn, QHeaderView::Fixed);
    horizontalHeader()->setSectionResizeMode(DiscDumpModel::BytesColumn, QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(DiscDumpModel::DataColumn, QHeaderView::Fixed);
    horizontalHeader()->resizeSection(
        DiscDumpModel::SectorColumn, fontMetrics().horizontalAdvance(QStringLiteral("00")) + 12);
    horizontalHeader()->resizeSection(
        DiscDumpModel::AddressColumn, fontMetrics().horizontalAdvance(QStringLiteral("0000  ")) + 8);
    horizontalHeader()->resizeSection(
        DiscDumpModel::DataColumn,
        fontMetrics().horizontalAdvance(QLatin1Char('0')) * 17 + 16);
}

int DiscDumpView::byte_count_at_row(int row) const
{
    const auto *dump_model = qobject_cast<const DiscDumpModel *>(model());
    return dump_model ? dump_model->byte_count_at(row) : 0;
}

unsigned int DiscDumpView::byte_address_at(int row, int byte_index) const
{
    const auto *dump_model = qobject_cast<const DiscDumpModel *>(model());
    return dump_model ? dump_model->address_at(row) + byte_index : 0;
}

bool DiscDumpView::locate_byte(
    unsigned int address, int& row, int& byte_index, byte& value) const
{
    const auto *dump_model = qobject_cast<const DiscDumpModel *>(model());
    return dump_model &&
        dump_model->locate_byte(address, row, byte_index, value);
}

int DiscDumpView::fully_visible_line_count() const
{
    const int row_height = verticalHeader()->defaultSectionSize();
    return row_height > 0
        ? std::max(1, viewport()->height() / row_height)
        : 1;
}

void DiscDumpView::wheelEvent(QWheelEvent *event)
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

void DiscDumpView::resizeEvent(QResizeEvent *event)
{
    QTableView::resizeEvent(event);
    update_visible_line_count();
}

void DiscDumpView::showEvent(QShowEvent *event)
{
    QTableView::showEvent(event);
    update_visible_line_count();
}

void DiscDumpView::update_visible_line_count()
{
    const int row_height = verticalHeader()->defaultSectionSize();
    const int viewport_height = viewport()->height();
    const int line_count = row_height > 0
        ? std::max(1, (viewport_height + row_height - 1) / row_height)
        : 1;
    const int complete_line_count = fully_visible_line_count();
    if (line_count != last_visible_line_count ||
        complete_line_count != last_fully_visible_line_count) {
        last_visible_line_count = line_count;
        last_fully_visible_line_count = complete_line_count;
        emit visible_line_count_changed(line_count);
    }
}
