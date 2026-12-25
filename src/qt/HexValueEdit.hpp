#ifndef HEXVALUEEDIT_HPP
#define HEXVALUEEDIT_HPP

#include <QLineEdit>

class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

class HexValueEdit final : public QLineEdit
{
    Q_OBJECT

public:
    enum class Access {
        ReadOnly,
        Editable
    };

    explicit HexValueEdit(int digits, QWidget *parent = nullptr);
    HexValueEdit(int digits, Access access, QWidget *parent = nullptr);

    void set_hex_value(unsigned int value);
    unsigned int hex_value(bool *valid = nullptr) const;
    void set_binary_value(unsigned int value);
    void set_binary_mode();
    void set_alert(bool alert);
    void set_highlighted(bool highlighted);

signals:
    void valueEdited(unsigned int value);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    bool try_replace_digit(int position, QChar digit);
    void move_block_cursor(int position);
    void paste_hex_value();
    unsigned int edited_value() const;

    int digits;
    bool binary_mode = false;
};

#endif // HEXVALUEEDIT_HPP
