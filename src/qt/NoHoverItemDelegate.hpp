#ifndef NOHOVERITEMDELEGATE_HPP
#define NOHOVERITEMDELEGATE_HPP

#include <QStyledItemDelegate>
#include <QStyle>
#include <QStyleOptionViewItem>

class NoHoverItemDelegate final : public QStyledItemDelegate
{
public:
    explicit NoHoverItemDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

    void paint(QPainter *painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyleOptionViewItem no_hover(option);
        no_hover.state &= ~QStyle::State_MouseOver;
        QStyledItemDelegate::paint(painter, no_hover, index);
    }
};

#endif // NOHOVERITEMDELEGATE_HPP
