#include "JoystickConfigurationDialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <utility>

class JoystickTestWidget final : public QWidget
{
public:
    explicit JoystickTestWidget(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(230, 145);
    }

    void set_state(float x, float y, bool fire1, bool fire2, bool available)
    {
        this->x = x; this->y = y;
        this->fire1 = fire1; this->fire2 = fire2;
        this->available = available;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF area(10, 10, width() - 88, height() - 20);
        painter.setPen(palette().color(QPalette::Mid));
        painter.setBrush(palette().color(QPalette::Base));
        painter.drawRect(area);
        painter.drawLine(QPointF(area.center().x(), area.top()),
                         QPointF(area.center().x(), area.bottom()));
        painter.drawLine(QPointF(area.left(), area.center().y()),
                         QPointF(area.right(), area.center().y()));

        if (available) {
            const QPointF position(area.center().x() + x * area.width() * 0.45,
                                   area.center().y() + y * area.height() * 0.45);
            painter.setPen(Qt::NoPen);
            painter.setBrush(palette().color(QPalette::Highlight));
            painter.drawEllipse(position, 6, 6);
        }

        const auto draw_button = [&painter, this](int cy, bool pressed,
                                                  const QString& text) {
            const QPoint center(width() - 40, cy);
            painter.setPen(palette().color(QPalette::Text));
            painter.setBrush(pressed ? palette().color(QPalette::Highlight)
                                     : palette().color(QPalette::Button));
            painter.drawEllipse(center, 12, 12);
            painter.drawText(QRect(center.x() + 18, cy - 12, 24, 24),
                             Qt::AlignVCenter, text);
        };
        draw_button(height() / 2 - 20, fire1, QStringLiteral("1"));
        draw_button(height() / 2 + 20, fire2, QStringLiteral("2"));
    }

private:
    float x = 0.0f;
    float y = 0.0f;
    bool fire1 = false;
    bool fire2 = false;
    bool available = false;
};

namespace {

void fill_numbered_combo(QComboBox *combo, int count, const QString& prefix)
{
    const int old = combo->currentData().toInt();
    QSignalBlocker blocker(combo);
    combo->clear();
    for (int index = 0; index < count; ++index) {
        combo->addItem(QObject::tr("%1 %2").arg(prefix).arg(index), index);
    }
    combo->setCurrentIndex(std::clamp(old, 0, std::max(0, count - 1)));
}

void fill_button_combo(QComboBox *combo, int count)
{
    const int old = combo->currentData().toInt();
    QSignalBlocker blocker(combo);
    combo->clear();
    combo->addItem(QObject::tr("Not assigned"), -1);
    for (int index = 0; index < count; ++index) {
        combo->addItem(QObject::tr("Button %1").arg(index), index);
    }
    const int restored = combo->findData(old);
    combo->setCurrentIndex(restored >= 0 ? restored : 0);
}

} // namespace

JoystickConfigurationDialog::JoystickConfigurationDialog(
    JoystickConfigurations configurations, const JoystickSnapshot& snapshot,
    QWidget *parent)
    : QDialog(parent), configurations(std::move(configurations)), snapshot(snapshot)
{
    setWindowTitle(tr("Configure joystick"));
    resize(520, 590);
    auto *main_layout = new QVBoxLayout(this);

    auto *port_layout = new QHBoxLayout;
    port_layout->addWidget(new QLabel(tr("CPC joystick:"), this));
    port_combo = new QComboBox(this);
    port_combo->addItem(tr("Joystick 1"));
    port_combo->addItem(tr("Joystick 2"));
    port_layout->addWidget(port_combo, 1);
    main_layout->addLayout(port_layout);

    auto *device_group = new QGroupBox(tr("Device"), this);
    auto *device_layout = new QVBoxLayout(device_group);
    enabled_check = new QCheckBox(tr("Enable joystick"), device_group);
    device_layout->addWidget(enabled_check);
    device_combo = new QComboBox(device_group);
    device_layout->addWidget(device_combo);
    device_status = new QLabel(device_group);
    device_layout->addWidget(device_status);
    main_layout->addWidget(device_group);

    auto *axes_group = new QGroupBox(tr("Axes"), this);
    auto *axes_layout = new QFormLayout(axes_group);
    horizontal_axis_combo = new QComboBox(axes_group);
    vertical_axis_combo = new QComboBox(axes_group);
    invert_horizontal_check = new QCheckBox(tr("Invert"), axes_group);
    invert_vertical_check = new QCheckBox(tr("Invert"), axes_group);
    auto *horizontal_axis_layout = new QHBoxLayout;
    horizontal_axis_layout->addWidget(horizontal_axis_combo, 1);
    horizontal_axis_layout->addWidget(invert_horizontal_check);
    auto *vertical_axis_layout = new QHBoxLayout;
    vertical_axis_layout->addWidget(vertical_axis_combo, 1);
    vertical_axis_layout->addWidget(invert_vertical_check);
    axes_layout->addRow(tr("X axis:"), horizontal_axis_layout);
    axes_layout->addRow(tr("Y axis:"), vertical_axis_layout);

    const auto make_dead_zone = [axes_group](QSlider *&slider, QLabel *&value) {
        auto *layout = new QHBoxLayout;
        slider = new QSlider(Qt::Horizontal, axes_group);
        slider->setRange(0, 32767);
        slider->setSingleStep(512);
        value = new QLabel(axes_group);
        value->setMinimumWidth(42);
        layout->addWidget(slider, 1);
        layout->addWidget(value);
        return layout;
    };
    axes_layout->addRow(tr("X dead zone:"),
                        make_dead_zone(horizontal_dead_zone_slider,
                                       horizontal_dead_zone_value));
    axes_layout->addRow(tr("Y dead zone:"),
                        make_dead_zone(vertical_dead_zone_slider,
                                       vertical_dead_zone_value));
    main_layout->addWidget(axes_group);

    auto *buttons_group = new QGroupBox(tr("Buttons"), this);
    auto *buttons_layout = new QFormLayout(buttons_group);
    fire_1_combo = new QComboBox(buttons_group);
    fire_2_combo = new QComboBox(buttons_group);
    buttons_layout->addRow(tr("Fire 1:"), fire_1_combo);
    buttons_layout->addRow(tr("Fire 2:"), fire_2_combo);
    main_layout->addWidget(buttons_group);

    auto *test_group = new QGroupBox(tr("Test"), this);
    auto *test_layout = new QVBoxLayout(test_group);
    test_widget = new JoystickTestWidget(test_group);
    test_layout->addWidget(test_widget);
    main_layout->addWidget(test_group, 1);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Reset,
        this);
    main_layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::Reset), &QPushButton::clicked,
            this, [this] {
        store_current_port();
        const bool enabled = this->configurations[current_port].enabled;
        const std::string guid = this->configurations[current_port].device_guid;
        const int occurrence = this->configurations[current_port].device_occurrence;
        this->configurations[current_port] = {};
        this->configurations[current_port].enabled = enabled;
        this->configurations[current_port].device_guid = guid;
        this->configurations[current_port].device_occurrence = occurrence;
        load_current_port();
    });

    connect(port_combo, &QComboBox::currentIndexChanged, this, [this](int port) {
        store_current_port(); current_port = port; load_current_port();
    });
    connect(device_combo, &QComboBox::currentIndexChanged, this, [this] {
        if (updating) return;
        store_current_port(); rebuild_controls_for_device(); update_enabled_state(); update_test();
    });
    connect(enabled_check, &QCheckBox::toggled, this,
            [this] { update_enabled_state(); update_test(); });
    const auto changed = [this] { if (!updating) { store_current_port(); update_test(); } };
    connect(horizontal_axis_combo, &QComboBox::currentIndexChanged, this, changed);
    connect(vertical_axis_combo, &QComboBox::currentIndexChanged, this, changed);
    connect(fire_1_combo, &QComboBox::currentIndexChanged, this, changed);
    connect(fire_2_combo, &QComboBox::currentIndexChanged, this, changed);
    connect(invert_horizontal_check, &QCheckBox::toggled, this, changed);
    connect(invert_vertical_check, &QCheckBox::toggled, this, changed);
    connect(horizontal_dead_zone_slider, &QSlider::valueChanged, this,
            [this, changed](int value) {
        horizontal_dead_zone_value->setText(
            tr("%1%").arg(static_cast<int>(std::lround(value * 100.0 / 32767.0))));
        changed();
    });
    connect(vertical_dead_zone_slider, &QSlider::valueChanged, this,
            [this, changed](int value) {
        vertical_dead_zone_value->setText(
            tr("%1%").arg(static_cast<int>(std::lround(value * 100.0 / 32767.0))));
        changed();
    });

    rebuild_devices();
    load_current_port();
}

JoystickConfigurations JoystickConfigurationDialog::joystick_configurations()
{
    store_current_port();
    return configurations;
}

void JoystickConfigurationDialog::set_joystick_snapshot(
    const JoystickSnapshot& new_snapshot)
{
    const bool same_topology = snapshot.devices.size() == new_snapshot.devices.size() &&
        std::equal(snapshot.devices.cbegin(), snapshot.devices.cend(),
                   new_snapshot.devices.cbegin(),
                   [](const JoystickDeviceState& left,
                      const JoystickDeviceState& right) {
            return left.instance_id == right.instance_id &&
                   left.guid == right.guid &&
                   left.occurrence == right.occurrence &&
                   left.axes.size() == right.axes.size() &&
                   left.buttons.size() == right.buttons.size();
        });
    if (!same_topology) store_current_port();
    snapshot = new_snapshot;
    if (!same_topology) rebuild_devices();
    update_test();
}

void JoystickConfigurationDialog::store_current_port()
{
    if (updating || current_port < 0 || current_port > 1) return;
    JoystickConfiguration& configuration = configurations[current_port];
    configuration.enabled = enabled_check->isChecked();
    if (const JoystickDeviceState *device = selected_device()) {
        configuration.device_guid = device->guid;
        configuration.device_occurrence = device->occurrence;
    }
    configuration.horizontal_axis = horizontal_axis_combo->currentData().toInt();
    configuration.vertical_axis = vertical_axis_combo->currentData().toInt();
    configuration.invert_horizontal = invert_horizontal_check->isChecked();
    configuration.invert_vertical = invert_vertical_check->isChecked();
    configuration.dead_zone_horizontal = horizontal_dead_zone_slider->value();
    configuration.dead_zone_vertical = vertical_dead_zone_slider->value();
    configuration.fire_1_button = fire_1_combo->currentData().toInt();
    configuration.fire_2_button = fire_2_combo->currentData().toInt();
}

void JoystickConfigurationDialog::load_current_port()
{
    updating = true;
    const JoystickConfiguration& configuration = configurations[current_port];
    enabled_check->setChecked(configuration.enabled);
    int device_index = -1;
    for (int index = 0; index < static_cast<int>(snapshot.devices.size()); ++index) {
        if (snapshot.devices[index].guid == configuration.device_guid &&
            snapshot.devices[index].occurrence == configuration.device_occurrence) {
            device_index = index; break;
        }
    }
    if (device_index < 0 && configuration.device_guid.empty() &&
        !snapshot.devices.empty()) device_index = 0;
    device_combo->setCurrentIndex(device_index);
    rebuild_controls_for_device();
    horizontal_axis_combo->setCurrentIndex(horizontal_axis_combo->findData(configuration.horizontal_axis));
    vertical_axis_combo->setCurrentIndex(vertical_axis_combo->findData(configuration.vertical_axis));
    const int fire_1_index = fire_1_combo->findData(configuration.fire_1_button);
    const int fire_2_index = fire_2_combo->findData(configuration.fire_2_button);
    fire_1_combo->setCurrentIndex(fire_1_index >= 0 ? fire_1_index : 0);
    fire_2_combo->setCurrentIndex(fire_2_index >= 0 ? fire_2_index : 0);
    invert_horizontal_check->setChecked(configuration.invert_horizontal);
    invert_vertical_check->setChecked(configuration.invert_vertical);
    horizontal_dead_zone_slider->setValue(configuration.dead_zone_horizontal);
    vertical_dead_zone_slider->setValue(configuration.dead_zone_vertical);
    horizontal_dead_zone_value->setText(
        tr("%1%").arg(static_cast<int>(std::lround(
            configuration.dead_zone_horizontal * 100.0 / 32767.0))));
    vertical_dead_zone_value->setText(
        tr("%1%").arg(static_cast<int>(std::lround(
            configuration.dead_zone_vertical * 100.0 / 32767.0))));
    updating = false;
    update_enabled_state();
    update_test();
}

void JoystickConfigurationDialog::rebuild_devices()
{
    const JoystickConfiguration& configuration = configurations[current_port];
    QSignalBlocker blocker(device_combo);
    device_combo->clear();
    for (int index = 0; index < static_cast<int>(snapshot.devices.size()); ++index) {
        const JoystickDeviceState& device = snapshot.devices[index];
        QString name = QString::fromUtf8(device.name.c_str());
        if (std::count_if(snapshot.devices.cbegin(), snapshot.devices.cend(),
                          [&device](const JoystickDeviceState& item) {
                              return item.guid == device.guid;
                          }) > 1) {
            name += tr(" (%1)").arg(device.occurrence + 1);
        }
        device_combo->addItem(name, index);
        if (device.guid == configuration.device_guid &&
            device.occurrence == configuration.device_occurrence)
            device_combo->setCurrentIndex(device_combo->count() - 1);
    }
    if (device_combo->count() == 0) device_combo->setCurrentIndex(-1);
    rebuild_controls_for_device();
    update_enabled_state();
}

void JoystickConfigurationDialog::rebuild_controls_for_device()
{
    const JoystickDeviceState *device = selected_device();
    const int axes = device ? static_cast<int>(device->axes.size()) : 0;
    const int buttons = device ? static_cast<int>(device->buttons.size()) : 0;
    fill_numbered_combo(horizontal_axis_combo, axes, tr("Axis"));
    fill_numbered_combo(vertical_axis_combo, axes, tr("Axis"));
    fill_button_combo(fire_1_combo, buttons);
    fill_button_combo(fire_2_combo, buttons);
}

const JoystickDeviceState *JoystickConfigurationDialog::selected_device() const
{
    if (device_combo->currentIndex() < 0) return nullptr;
    const int index = device_combo->currentData().toInt();
    return index >= 0 && index < static_cast<int>(snapshot.devices.size())
        ? &snapshot.devices[index] : nullptr;
}

void JoystickConfigurationDialog::update_enabled_state()
{
    const bool present = selected_device() != nullptr;
    const bool enabled = enabled_check->isChecked() && present;
    device_status->setText(present ? tr("OK — joystick found")
                                   : tr("No joystick found"));
    horizontal_axis_combo->setEnabled(enabled);
    vertical_axis_combo->setEnabled(enabled);
    invert_horizontal_check->setEnabled(enabled);
    invert_vertical_check->setEnabled(enabled);
    horizontal_dead_zone_slider->setEnabled(enabled);
    vertical_dead_zone_slider->setEnabled(enabled);
    fire_1_combo->setEnabled(enabled);
    fire_2_combo->setEnabled(enabled);
}

void JoystickConfigurationDialog::update_test()
{
    const JoystickDeviceState *device = selected_device();
    if (!device || !enabled_check->isChecked()) {
        test_widget->set_state(0, 0, false, false, false);
        return;
    }
    const JoystickConfiguration& configuration = configurations[current_port];
    const auto axis = [device](int index) {
        return index >= 0 && index < static_cast<int>(device->axes.size())
            ? static_cast<float>(device->axes[index]) / 32767.0f : 0.0f;
    };
    const auto button = [device](int index) {
        return index >= 0 && index < static_cast<int>(device->buttons.size()) &&
               device->buttons[index];
    };
    float x = axis(configuration.horizontal_axis);
    float y = axis(configuration.vertical_axis);
    if (configuration.invert_horizontal) x = -x;
    if (configuration.invert_vertical) y = -y;
    test_widget->set_state(x, y, button(configuration.fire_1_button),
                           button(configuration.fire_2_button), true);
}
