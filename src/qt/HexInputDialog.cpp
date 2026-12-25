#include "HexInputDialog.hpp"

#include "HexValueEdit.hpp"

#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

std::optional<word> ask_hex_value(QWidget *parent,
                                  const QString& title,
                                  const QString& prompt,
                                  word initial_value)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(title);

    auto *layout = new QVBoxLayout(&dialog);
    auto *value_layout = new QGridLayout;
    auto *value = new HexValueEdit(4, HexValueEdit::Access::Editable, &dialog);
    value->set_hex_value(initial_value);
    value_layout->addWidget(new QLabel(prompt, &dialog), 0, 0);
    value_layout->addWidget(value, 0, 1);
    layout->addLayout(value_layout);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted,
                     &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected,
                     &dialog, &QDialog::reject);

    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    const auto update_ok = [value, ok] {
        ok->setEnabled(value->hasAcceptableInput());
    };
    QObject::connect(value, &QLineEdit::textChanged, &dialog, update_ok);
    update_ok();
    layout->addWidget(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    value->setCursorPosition(0);
    value->setFocus();

    if (dialog.exec() != QDialog::Accepted) return std::nullopt;

    bool valid = false;
    const unsigned int result = value->hex_value(&valid);
    return valid ? std::optional<word>(static_cast<word>(result)) : std::nullopt;
}

std::optional<HexRange> ask_hex_value_range(QWidget *parent,
                                            const QString& title,
                                            const QString& from_prompt,
                                            const QString& to_prompt,
                                            word initial_from,
                                            word initial_to)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(title);

    auto *layout = new QVBoxLayout(&dialog);
    auto *range_layout = new QGridLayout;
    auto *from = new HexValueEdit(4, HexValueEdit::Access::Editable, &dialog);
    auto *to = new HexValueEdit(4, HexValueEdit::Access::Editable, &dialog);
    from->set_hex_value(initial_from);
    to->set_hex_value(initial_to);

    range_layout->addWidget(new QLabel(from_prompt, &dialog), 0, 0);
    range_layout->addWidget(from, 0, 1);
    range_layout->addWidget(new QLabel(to_prompt, &dialog), 1, 0);
    range_layout->addWidget(to, 1, 1);
    layout->addLayout(range_layout);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted,
                     &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected,
                     &dialog, &QDialog::reject);

    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    const auto update_ok = [from, to, ok] {
        bool from_valid = false;
        bool to_valid = false;
        const unsigned int first = from->hex_value(&from_valid);
        const unsigned int last = to->hex_value(&to_valid);
        ok->setEnabled(from_valid && to_valid && first <= last);
    };
    QObject::connect(from, &QLineEdit::textChanged, &dialog, update_ok);
    QObject::connect(to, &QLineEdit::textChanged, &dialog, update_ok);
    update_ok();
    layout->addWidget(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    from->setCursorPosition(0);
    from->setFocus();

    if (dialog.exec() != QDialog::Accepted) return std::nullopt;

    bool from_valid = false;
    bool to_valid = false;
    const unsigned int first = from->hex_value(&from_valid);
    const unsigned int last = to->hex_value(&to_valid);
    if (!from_valid || !to_valid || first > last) return std::nullopt;

    return HexRange{
        static_cast<word>(first),
        static_cast<word>(last)
    };
}
