#include "DisassemblyView.hpp"

#include "DisassemblyMarkerDelegate.hpp"
#include "DisassemblyModel.hpp"
#include "NoHoverItemDelegate.hpp"

#include <algorithm>
#include <QAbstractItemView>
#include <QContextMenuEvent>
#include <QFocusEvent>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QWheelEvent>

DisassemblyView::DisassemblyView(QWidget *parent)
    : QTableView(parent)
    , last_visible_line_count(0)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::NoSelection);
    setFocusPolicy(Qt::ClickFocus);
    setTabKeyNavigation(false);
    setShowGrid(false);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    horizontalHeader()->setVisible(false);
    verticalHeader()->setVisible(false);
    verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 6);
    setItemDelegate(new NoHoverItemDelegate(this));
    setItemDelegateForColumn(DisassemblyModel::MarkerColumn,
                             new DisassemblyMarkerDelegate(this));
}

void DisassemblyView::setModel(QAbstractItemModel *new_model)
{
    QTableView::setModel(new_model);

    connect(new_model, &QAbstractItemModel::modelReset, this, [this] {
        setCurrentIndex(QModelIndex());
        clearSelection();
    });

    horizontalHeader()->setStretchLastSection(false);
    horizontalHeader()->setSectionResizeMode(DisassemblyModel::MarkerColumn, QHeaderView::Fixed);
    horizontalHeader()->setSectionResizeMode(DisassemblyModel::AddressColumn, QHeaderView::ResizeToContents);
    horizontalHeader()->setSectionResizeMode(DisassemblyModel::BytesColumn, QHeaderView::Fixed);
    horizontalHeader()->setSectionResizeMode(DisassemblyModel::OpcodeColumn, QHeaderView::ResizeToContents);
    horizontalHeader()->setSectionResizeMode(DisassemblyModel::ParameterColumn, QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(DisassemblyModel::AsciiColumn, QHeaderView::ResizeToContents);
    horizontalHeader()->resizeSection(DisassemblyModel::MarkerColumn, 42);
    horizontalHeader()->resizeSection(
        DisassemblyModel::BytesColumn,
        fontMetrics().horizontalAdvance(QStringLiteral("FF FF FF FF")) + 42);
}

void DisassemblyView::focusInEvent(QFocusEvent *event)
{
    QTableView::focusInEvent(event);
    setCurrentIndex(QModelIndex());
    clearSelection();
}

void DisassemblyView::focusOutEvent(QFocusEvent *event)
{
    QTableView::focusOutEvent(event);
    setCurrentIndex(QModelIndex());
    clearSelection();
}

void DisassemblyView::wheelEvent(QWheelEvent *event)
{
    const int delta = event->angleDelta().y();
    if (delta != 0) {
        emit navigation_requested(delta > 0
            ? DebuggerNavigation::PreviousInstruction
            : DebuggerNavigation::NextInstruction, 0);
        event->accept();
        return;
    }
    QTableView::wheelEvent(event);
}

void DisassemblyView::keyPressEvent(QKeyEvent *event)
{
    DebuggerNavigation navigation;
    switch (event->key()) {
        case Qt::Key_Up: navigation = DebuggerNavigation::PreviousInstruction; break;
        case Qt::Key_Down: navigation = DebuggerNavigation::NextInstruction; break;
        case Qt::Key_PageUp: navigation = DebuggerNavigation::PreviousPage; break;
        case Qt::Key_PageDown: navigation = DebuggerNavigation::NextPage; break;
        case Qt::Key_Home: navigation = DebuggerNavigation::FollowPC; break;
        default:
            QTableView::keyPressEvent(event);
            return;
    }

    emit navigation_requested(navigation, 0);
    event->accept();
}

void DisassemblyView::mousePressEvent(QMouseEvent *event)
{
    const QModelIndex index = indexAt(event->pos());
    setFocus(Qt::MouseFocusReason);
    setCurrentIndex(QModelIndex());
    clearSelection();
    if (event->button() == Qt::LeftButton && index.isValid() &&
        index.column() == DisassemblyModel::MarkerColumn) {
        emit breakpoint_toggle_requested(address_at(event->pos()));
    }
    event->accept();
}

void DisassemblyView::contextMenuEvent(QContextMenuEvent *event)
{
    const QModelIndex index = indexAt(event->pos());
    const word address = index.isValid() ? address_at(event->pos()) : 0;
    emit debug_menu_requested(address, index.isValid(), event->globalPos());
    event->accept();
}

word DisassemblyView::address_at(const QPoint& position) const
{
    const QModelIndex index = indexAt(position);
    const auto *disassembly_model = qobject_cast<const DisassemblyModel *>(model());
    return index.isValid() && disassembly_model ? disassembly_model->address_at(index.row()) : 0;
}

void DisassemblyView::resizeEvent(QResizeEvent *event)
{
    QTableView::resizeEvent(event);
    update_visible_line_count();
}

void DisassemblyView::showEvent(QShowEvent *event)
{
    QTableView::showEvent(event);
    update_visible_line_count();
}

void DisassemblyView::update_visible_line_count()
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
