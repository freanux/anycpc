#ifndef DISASSEMBLYVIEW_HPP
#define DISASSEMBLYVIEW_HPP

#include <QTableView>

#include "EmulationCommands.hpp"

class QContextMenuEvent;
class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QResizeEvent;
class QShowEvent;
class QWheelEvent;

class DisassemblyView final : public QTableView
{
    Q_OBJECT

public:
    explicit DisassemblyView(QWidget *parent = nullptr);
    void setModel(QAbstractItemModel *model) override;

signals:
    void navigation_requested(DebuggerNavigation navigation, word address);
    void breakpoint_toggle_requested(word address);
    void debug_menu_requested(word address, bool address_valid,
                              const QPoint& global_position);
    void visible_line_count_changed(int line_count);

protected:
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    int last_visible_line_count;

    word address_at(const QPoint& position) const;
    void update_visible_line_count();
};

#endif // DISASSEMBLYVIEW_HPP
