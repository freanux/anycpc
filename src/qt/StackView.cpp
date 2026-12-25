#include "StackView.hpp"

#include "StackModel.hpp"
#include "NoHoverItemDelegate.hpp"

#include <algorithm>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QResizeEvent>
#include <QShowEvent>
#include <QWheelEvent>

StackView::StackView(QWidget *parent)
    : QTableView(parent)
    , last_visible_line_count(0)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::NoSelection);
    setFocusPolicy(Qt::NoFocus);
    setShowGrid(false);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    horizontalHeader()->setVisible(false);
    verticalHeader()->setVisible(false);
    verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 6);
    setItemDelegate(new NoHoverItemDelegate(this));
}

void StackView::setModel(QAbstractItemModel *new_model)
{
    QTableView::setModel(new_model);

    horizontalHeader()->setStretchLastSection(false);
    horizontalHeader()->setSectionResizeMode(StackModel::AddressColumn, QHeaderView::ResizeToContents);
    horizontalHeader()->setSectionResizeMode(StackModel::ValueColumn, QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(StackModel::DataColumn, QHeaderView::ResizeToContents);
}

void StackView::wheelEvent(QWheelEvent *event)
{
    const int delta = event->angleDelta().y();
    if (delta != 0) {
        constexpr int WheelScrollLines = 3;
        const int lines = WheelScrollLines;
        emit scroll_lines_requested(delta > 0 ? -lines : lines);
        event->accept();
        return;
    }
    QTableView::wheelEvent(event);
}

void StackView::resizeEvent(QResizeEvent *event)
{
    QTableView::resizeEvent(event);
    update_visible_line_count();
}

void StackView::showEvent(QShowEvent *event)
{
    QTableView::showEvent(event);
    update_visible_line_count();
}

void StackView::update_visible_line_count()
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
