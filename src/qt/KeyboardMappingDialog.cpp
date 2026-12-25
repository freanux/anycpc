#include "KeyboardMappingDialog.hpp"
#include "Keyboard.hpp"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSizePolicy>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>
#include <utility>
#include <vector>

namespace {

QString key_name(QKeyEvent *event)
{
    QString name = QKeySequence(event->key()).toString(QKeySequence::NativeText);
    if (name.isEmpty()) name = event->text();
    if (event->modifiers().testFlag(Qt::KeypadModifier) &&
        !name.startsWith(QStringLiteral("Num "))) {
        name.prepend(QStringLiteral("Num "));
    }
    return name.isEmpty() ? QObject::tr("Scan code %1").arg(event->nativeScanCode())
                          : name;
}

class KeyCaptureDialog final : public QDialog
{
public:
    explicit KeyCaptureDialog(QWidget *parent)
        : QDialog(parent), assigned(false)
    {
        setWindowTitle(tr("Set key"));
        auto *layout = new QVBoxLayout(this);
        auto *label = new QLabel(tr("Press the key to assign."), this);
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);
        auto *none = new QPushButton(tr("No assignment"), this);
        connect(none, &QPushButton::clicked, this, [this] {
            key = {};
            assigned = true;
            accept();
        });
        layout->addWidget(none);
        setMinimumWidth(280);
    }

    bool has_assignment() const { return assigned; }
    const HostKey& host_key() const { return key; }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (!event->isAutoRepeat() && event->nativeScanCode() != 0) {
            key.scan_code = event->nativeScanCode();
            key.name = key_name(event).toUtf8().toStdString();
            assigned = true;
            accept();
            return;
        }
        QDialog::keyPressEvent(event);
    }

private:
    HostKey key;
    bool assigned;
};

struct KeyButton {
    QPushButton *button;
    int cpc_key;
    QString qwerty;
    QString azerty;
};

} // namespace

class CpcKeyboardWidget final : public QWidget
{
public:
    explicit CpcKeyboardWidget(QWidget *parent = nullptr)
        : QWidget(parent), current_key(Keyboard::KeyEsc),
          layout_type(KeyboardLayout::Qwerty)
    {
        auto *layout = new QGridLayout(this);
        layout->setSpacing(2);
        layout->setContentsMargins(0, 0, 0, 0);

        const auto add = [this, layout](int key, QString qwerty, QString azerty,
                                        int row, int column, int column_span = 2,
                                        int row_span = 1) {
            auto *button = new QPushButton(this);
            button->setCheckable(true);
            button->setMinimumSize(42, 42);
            button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
            layout->addWidget(button, row, column, row_span, column_span);
            buttons.push_back({button, key, std::move(qwerty), std::move(azerty)});
            connect(button, &QPushButton::clicked, this, [this, key] {
                set_current_key(key);
                if (selected) selected(key);
            });
        };

        add(Keyboard::KeyEsc, "ESC", "ESC", 0, 0);
        add(Keyboard::Key1, "1\n!", "1\n&", 0, 2);
        add(Keyboard::Key2, "2\n\"", "2\né", 0, 4);
        add(Keyboard::Key3, "3\n#", "3\n\"", 0, 6);
        add(Keyboard::Key4, "4\n$", "4\n'", 0, 8);
        add(Keyboard::Key5Joy1Down, "5\n%", "5\n(", 0, 10);
        add(Keyboard::Key6Joy1Up, "6\n&", "6\n-", 0, 12);
        add(Keyboard::Key7, "7\n'", "7\nè", 0, 14);
        add(Keyboard::Key8, "8\n(", "8\n_", 0, 16);
        add(Keyboard::Key9, "9\n)", "9\nç", 0, 18);
        add(Keyboard::Key0, "0\n_", "0\nà", 0, 20);
        add(Keyboard::KeyEqual, "-\n=", ")\n°", 0, 22);
        add(Keyboard::KeyPower, "£\n↑", "=\n+", 0, 24);
        add(Keyboard::KeyClr, "CLR", "CLR", 0, 26);
        add(Keyboard::KeyDel, "DEL", "DEL", 0, 28);
        add(Keyboard::KeyNumpadF7, "f7", "f7", 0, 32);
        add(Keyboard::KeyNumpadF8, "f8", "f8", 0, 34);
        add(Keyboard::KeyNumpadF9, "f9", "f9", 0, 36);
        add(Keyboard::KeyJoy0Up, "↑", "↑", 0, 42);

        add(Keyboard::KeyTab, "TAB", "TAB", 1, 0, 3);
        add(Keyboard::KeyQ, "Q", "A", 1, 3);
        add(Keyboard::KeyW, "W", "Z", 1, 5);
        add(Keyboard::KeyE, "E", "E", 1, 7);
        add(Keyboard::KeyRJoy1Left, "R", "R", 1, 9);
        add(Keyboard::KeyTJoy1Right, "T", "T", 1, 11);
        add(Keyboard::KeyY, "Y", "Y", 1, 13);
        add(Keyboard::KeyU, "U", "U", 1, 15);
        add(Keyboard::KeyI, "I", "I", 1, 17);
        add(Keyboard::KeyO, "O", "O", 1, 19);
        add(Keyboard::KeyP, "P", "P", 1, 21);
        add(Keyboard::KeyAt, "@", "à\n@", 1, 23);
        add(Keyboard::KeySquareBracketOpen, "[\n{", "^\n¨", 1, 25);
        add(Keyboard::KeyReturn, "RET", "RET", 1, 27, 3, 2);
        add(Keyboard::KeyNumpadF4, "f4", "f4", 1, 32);
        add(Keyboard::KeyNumpadF5, "f5", "f5", 1, 34);
        add(Keyboard::KeyNumpadF6, "f6", "f6", 1, 36);
        add(Keyboard::KeyJoy0Left, "←", "←", 1, 40);
        add(Keyboard::KeyJoy0Right, "→", "→", 1, 44);

        add(Keyboard::KeyCapsLock, "CAPS", "CAPS", 2, 0, 3);
        add(Keyboard::KeyA, "A", "Q", 2, 3);
        add(Keyboard::KeyS, "S", "S", 2, 5);
        add(Keyboard::KeyD, "D", "D", 2, 7);
        add(Keyboard::KeyFJoy1Fire1, "F", "F", 2, 9);
        add(Keyboard::KeyGJoy1Fire2, "G", "G", 2, 11);
        add(Keyboard::KeyH, "H", "H", 2, 13);
        add(Keyboard::KeyJ, "J", "J", 2, 15);
        add(Keyboard::KeyK, "K", "K", 2, 17);
        add(Keyboard::KeyL, "L", "L", 2, 19);
        add(Keyboard::KeyMultiply, "*\n:", "M", 2, 21);
        add(Keyboard::KeyPlus, "+\n;", "%\nù", 2, 23);
        add(Keyboard::KeySquareBracketClose, "]\n}", "£\n#", 2, 25);
        add(Keyboard::KeyNumpadF1, "f1", "f1", 2, 32);
        add(Keyboard::KeyNumpadF2, "f2", "f2", 2, 34);
        add(Keyboard::KeyNumpadF3, "f3", "f3", 2, 36);
        add(Keyboard::KeyJoy0Down, "↓", "↓", 2, 42);

        add(Keyboard::KeyShift, "SHIFT", "SHIFT", 3, 0, 4);
        add(Keyboard::KeyZ, "Z", "W", 3, 4);
        add(Keyboard::KeyX, "X", "X", 3, 6);
        add(Keyboard::KeyC, "C", "C", 3, 8);
        add(Keyboard::KeyV, "V", "V", 3, 10);
        add(Keyboard::KeyB, "B", "B", 3, 12);
        add(Keyboard::KeyN, "N", "N", 3, 14);
        add(Keyboard::KeyM, "M", ",\n?", 3, 16);
        add(Keyboard::KeyPointyBracketOpen, "<\n,", ";\n.", 3, 18);
        add(Keyboard::KeyPointyBracketClose, ">\n.", ":\n/", 3, 20);
        add(Keyboard::KeyQuestion, "?\n/", "!\n§", 3, 22);
        add(Keyboard::KeyBackslash, "\\\n|", "@\n\\", 3, 24);
        add(Keyboard::KeyShift, "SHIFT", "SHIFT", 3, 26, 4);
        add(Keyboard::KeyNumpadF0, "f0", "f0", 3, 32);
        add(Keyboard::KeyUp, "↑", "↑", 3, 34);
        add(Keyboard::KeyNumpadPeriod, ".", ".", 3, 36);
        add(Keyboard::KeyJoy0Fire1, "FIRE1\nX", "FIRE1\nX", 3, 40, 3);
        add(Keyboard::KeyJoy0Fire2, "FIRE2\nZ", "FIRE2\nZ", 3, 44, 3);

        add(Keyboard::KeyControl, "CONTROL", "CONTROL", 4, 0, 4);
        add(Keyboard::KeyCopy, "COPY", "COPY", 4, 4, 3);
        add(Keyboard::KeySpacebar, "", "", 4, 7, 15);
        add(Keyboard::KeyNumpadEnter, "ENTER", "ENTER", 4, 22, 8);
        add(Keyboard::KeyLeft, "←", "←", 4, 32);
        add(Keyboard::KeyDown, "↓", "↓", 4, 34);
        add(Keyboard::KeyRight, "→", "→", 4, 36);

        set_layout_type(layout_type);
        set_current_key(current_key);
    }

    std::function<void(int)> selected;

    void set_current_key(int key)
    {
        current_key = key;
        for (const KeyButton& item : buttons) {
            item.button->setChecked(item.cpc_key == key);
        }
    }

    void set_layout_type(KeyboardLayout type)
    {
        layout_type = type;
        for (const KeyButton& item : buttons) {
            item.button->setText(type == KeyboardLayout::Qwerty
                                     ? item.qwerty : item.azerty);
        }
    }

private:
    std::vector<KeyButton> buttons;
    int current_key;
    KeyboardLayout layout_type;
};

KeyboardMappingDialog::KeyboardMappingDialog(
    const KeyboardConfiguration& initial, QWidget *parent)
    : QDialog(parent), configuration(initial), keyboard(new CpcKeyboardWidget(this)),
      selected_cpc_key(Keyboard::KeyEsc), selected_alternative(0), selected_layer(0)
{
    setWindowTitle(tr("Keyboard mapping"));
    auto *main_layout = new QVBoxLayout(this);
    main_layout->addWidget(keyboard);
    keyboard->selected = [this](int key) { select_cpc_key(key); };

    auto *options = new QHBoxLayout;

    auto *assignment_group = new QGroupBox(this);
    auto *assignment_layout = new QGridLayout(assignment_group);
    auto *key_group = new QButtonGroup(this);
    for (int alternative = 0; alternative < 2; ++alternative) {
        key_buttons[alternative] = new QRadioButton(
            tr("Key %1").arg(alternative + 1), assignment_group);
        key_edits[alternative] = new QLineEdit(assignment_group);
        key_edits[alternative]->setReadOnly(true);
        key_group->addButton(key_buttons[alternative], alternative);
        assignment_layout->addWidget(key_buttons[alternative], alternative, 0);
        assignment_layout->addWidget(key_edits[alternative], alternative, 1);
        connect(key_buttons[alternative], &QRadioButton::clicked, this,
                [this, alternative] { selected_alternative = alternative; });
    }
    key_buttons[0]->setChecked(true);
    auto *set_button = new QPushButton(tr("Set"), assignment_group);
    connect(set_button, &QPushButton::clicked,
            this, &KeyboardMappingDialog::capture_key);
    assignment_layout->addWidget(set_button, 0, 2, 2, 1);
    options->addWidget(assignment_group, 3);

    auto *layout_group = new QGroupBox(this);
    auto *layout_options = new QVBoxLayout(layout_group);
    auto *layout_buttons = new QButtonGroup(this);
    auto *qwerty = new QRadioButton(tr("QWERTY"), layout_group);
    auto *azerty = new QRadioButton(tr("AZERTY"), layout_group);
    layout_buttons->addButton(qwerty);
    layout_buttons->addButton(azerty);
    layout_options->addWidget(qwerty);
    layout_options->addWidget(azerty);
    (configuration.layout == KeyboardLayout::Qwerty ? qwerty : azerty)
        ->setChecked(true);
    connect(qwerty, &QRadioButton::clicked, this, [this] {
        configuration.layout = KeyboardLayout::Qwerty;
        keyboard->set_layout_type(configuration.layout);
    });
    connect(azerty, &QRadioButton::clicked, this, [this] {
        configuration.layout = KeyboardLayout::Azerty;
        keyboard->set_layout_type(configuration.layout);
    });
    options->addWidget(layout_group);

    auto *layer_group = new QGroupBox(this);
    auto *layer_layout = new QGridLayout(layer_group);
    auto *layers = new QButtonGroup(this);
    for (int layer = 0; layer < 2; ++layer) {
        layer_buttons[layer] = new QRadioButton(
            tr("Layer %1").arg(layer + 1), layer_group);
        layers->addButton(layer_buttons[layer], layer);
        layer_layout->addWidget(layer_buttons[layer], layer, 0);
        connect(layer_buttons[layer], &QRadioButton::clicked, this,
                [this, layer] {
                    selected_layer = layer;
                    update_assignment_fields();
                });
    }
    layer_buttons[0]->setChecked(true);
    auto *reset = new QPushButton(tr("Reset"), layer_group);
    connect(reset, &QPushButton::clicked,
            this, &KeyboardMappingDialog::reset_mapping);
    layer_layout->addWidget(reset, 0, 1, 2, 1);
    options->addWidget(layer_group);
    main_layout->addLayout(options);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    main_layout->addWidget(buttons);

    keyboard->set_layout_type(configuration.layout);
    update_assignment_fields();
}

const KeyboardConfiguration& KeyboardMappingDialog::keyboard_configuration() const
{
    return configuration;
}

void KeyboardMappingDialog::select_cpc_key(int cpc_key)
{
    selected_cpc_key = cpc_key;
    update_assignment_fields();
}

void KeyboardMappingDialog::update_assignment_fields()
{
    for (int alternative = 0; alternative < 2; ++alternative) {
        const HostKey& key =
            configuration.mapping[selected_cpc_key][selected_layer][alternative];
        key_edits[alternative]->setText(
            key.is_assigned() ? QString::fromUtf8(key.name.c_str())
                              : tr("[no assignment]"));
    }
}

void KeyboardMappingDialog::capture_key()
{
    KeyCaptureDialog dialog(this);
    dialog.exec();
    if (!dialog.has_assignment()) return;
    configuration.mapping[selected_cpc_key][selected_layer][selected_alternative] =
        dialog.host_key();
    update_assignment_fields();
}

void KeyboardMappingDialog::reset_mapping()
{
    if (QMessageBox::question(this, tr("Reset keyboard mapping"),
                              tr("Restore the default keyboard mapping?"))
        != QMessageBox::Yes) {
        return;
    }
    const KeyboardLayout layout = configuration.layout;
    configuration = default_keyboard_configuration();
    configuration.layout = layout;
    update_assignment_fields();
}
