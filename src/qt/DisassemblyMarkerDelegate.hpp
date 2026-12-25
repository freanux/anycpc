#ifndef DISASSEMBLYMARKERDELEGATE_HPP
#define DISASSEMBLYMARKERDELEGATE_HPP

#include <QStyledItemDelegate>

class DisassemblyMarkerDelegate final : public QStyledItemDelegate
{
public:
    explicit DisassemblyMarkerDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;
};

#endif // DISASSEMBLYMARKERDELEGATE_HPP
