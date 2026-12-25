#ifndef BYTEDUMPVIEW_HPP
#define BYTEDUMPVIEW_HPP

#include <QMetaObject>
#include <QRect>
#include <QString>
#include <QTableView>

#include "Types.hpp"

#include <unordered_map>

class QFocusEvent;
class QColor;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;

class ByteDumpView : public QTableView
{
    Q_OBJECT

public:
    explicit ByteDumpView(int bytes_column, int data_column,
                          int edit_text_vertical_offset,
                          QWidget *parent = nullptr);
    void setModel(QAbstractItemModel *model) override;
    void set_byte_editing_enabled(bool enabled,
                                  unsigned int maximum_address);

signals:
    void byte_edited(unsigned int address, byte value);
    void reveal_edit_address_requested(unsigned int address);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

    virtual int byte_count_at_row(int row) const = 0;
    virtual unsigned int byte_address_at(int row, int byte_index) const = 0;
    virtual bool locate_byte(unsigned int address, int& row, int& byte_index,
                             byte& value) const = 0;

private:
    enum class EditMode {
        Hexadecimal,
        Character
    };

    QRect byte_rect(int row, int byte_index, EditMode mode) const;
    bool current_byte(byte& value) const;
    void select_byte(unsigned int address, EditMode mode, int nibble = 0);
    void move_byte(long long address, int nibble = -1);
    void replace_byte(byte value);
    void draw_byte(QPainter& painter, const QRect& rect, const QString& text,
                   const QColor& background, const QColor& foreground) const;

    const int bytes_column;
    const int data_column;
    const int edit_text_vertical_offset;
    bool editing_enabled;
    bool byte_selected;
    unsigned int selected_address;
    unsigned int maximum_address;
    EditMode edit_mode;
    int hex_nibble;
    std::unordered_map<unsigned int, byte> pending_values;
    QMetaObject::Connection model_reset_connection;
};

#endif // BYTEDUMPVIEW_HPP
