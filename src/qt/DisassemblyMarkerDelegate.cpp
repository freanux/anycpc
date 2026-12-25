#include "DisassemblyMarkerDelegate.hpp"

#include "DisassemblyModel.hpp"

#include <QApplication>
#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPolygon>
#include <QStyle>
#include <QStyleOptionViewItem>

DisassemblyMarkerDelegate::DisassemblyMarkerDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void DisassemblyMarkerDelegate::paint(QPainter *painter, const QStyleOptionViewItem& option,
                                      const QModelIndex& index) const
{
    QStyleOptionViewItem background(option);
    initStyleOption(&background, index);
    background.state &= ~QStyle::State_MouseOver;
    background.text.clear();
    background.icon = QIcon();

    QStyle *style = option.widget ? option.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &background, painter, option.widget);

    const bool walkpoint = index.data(DisassemblyModel::WalkpointRole).toBool();
    const bool breakpoint = index.data(DisassemblyModel::BreakpointRole).toBool();
    const bool current_pc = index.data(DisassemblyModel::CurrentPcRole).toBool();
    const int center_y = option.rect.center().y();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (walkpoint) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(25, 90, 210));
        painter->drawEllipse(QPoint(option.rect.left() + 7, center_y), 2, 2);
    }

    if (breakpoint) {
        painter->setPen(QColor(130, 20, 20));
        painter->setBrush(QColor(220, 45, 45));
        painter->drawEllipse(QPoint(option.rect.left() + 19, center_y), 6, 6);
    }

    if (current_pc) {
        const int tip_x = option.rect.right(); // - 2;
        const int head_x = tip_x - 6;
        const int tail_x = tip_x - 13;
        QPolygon arrow;
        arrow << QPoint(tail_x, center_y - 2)
              << QPoint(head_x, center_y - 2)
              << QPoint(head_x, center_y - 5)
              << QPoint(tip_x, center_y)
              << QPoint(head_x, center_y + 5)
              << QPoint(head_x, center_y + 2)
              << QPoint(tail_x, center_y + 2);
        painter->setPen(QColor(140, 105, 0));
        painter->setBrush(QColor(245, 195, 20));
        painter->drawPolygon(arrow);
    }

    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(QPen(option.palette.color(QPalette::Mid)));
    painter->drawLine(option.rect.topRight(), option.rect.bottomRight());

    painter->restore();
}
