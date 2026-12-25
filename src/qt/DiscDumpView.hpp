#ifndef DISCDUMPVIEW_HPP
#define DISCDUMPVIEW_HPP

#include "ByteDumpView.hpp"

class QResizeEvent;
class QShowEvent;
class QWheelEvent;

class DiscDumpView final : public ByteDumpView
{
    Q_OBJECT

public:
    explicit DiscDumpView(QWidget *parent = nullptr);
    void setModel(QAbstractItemModel *model) override;
    int fully_visible_line_count() const;

signals:
    void scroll_lines_requested(int lines);
    void visible_line_count_changed(int line_count);

protected:
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    int byte_count_at_row(int row) const override;
    unsigned int byte_address_at(int row, int byte_index) const override;
    bool locate_byte(unsigned int address, int& row, int& byte_index,
                     byte& value) const override;

private:
    int last_visible_line_count;
    int last_fully_visible_line_count;
    void update_visible_line_count();
};

#endif // DISCDUMPVIEW_HPP
