#ifndef KEYBOARDMAPPINGDIALOG_HPP
#define KEYBOARDMAPPINGDIALOG_HPP

#include "KeyboardMapping.hpp"

#include <QDialog>

class QLineEdit;
class QRadioButton;
class CpcKeyboardWidget;

class KeyboardMappingDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit KeyboardMappingDialog(const KeyboardConfiguration& configuration,
                                   QWidget *parent = nullptr);

    const KeyboardConfiguration& keyboard_configuration() const;

private:
    KeyboardConfiguration configuration;
    CpcKeyboardWidget *keyboard;
    QLineEdit *key_edits[2];
    QRadioButton *key_buttons[2];
    QRadioButton *layer_buttons[2];
    int selected_cpc_key;
    int selected_alternative;
    int selected_layer;

    void select_cpc_key(int cpc_key);
    void update_assignment_fields();
    void capture_key();
    void reset_mapping();
};

#endif // KEYBOARDMAPPINGDIALOG_HPP
