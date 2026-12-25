#ifndef HEXDUMPVIEW_HPP
#define HEXDUMPVIEW_HPP

#include "ByteDumpView.hpp"

#include "Types.hpp"

class QResizeEvent;
class QContextMenuEvent;
class QShowEvent;
class QWheelEvent;

class HexdumpView final : public ByteDumpView
{
    Q_OBJECT

public:
    explicit HexdumpView(QWidget *parent = nullptr);
    void setModel(QAbstractItemModel *model) override;

signals:
    void scroll_lines_requested(int lines);
    void visible_line_count_changed(int line_count);
    void find_memory_requested(word address);
    void goto_address_requested(word address);
    void save_memory_requested(word address);
    void load_memory_requested(word address);

protected:
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    int byte_count_at_row(int row) const override;
    unsigned int byte_address_at(int row, int byte_index) const override;
    bool locate_byte(unsigned int address, int& row, int& byte_index,
                     byte& value) const override;

private:
    int last_visible_line_count;

    void update_visible_line_count();
};

#endif // HEXDUMPVIEW_HPP
