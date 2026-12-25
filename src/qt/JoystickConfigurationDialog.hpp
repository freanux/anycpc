#ifndef JOYSTICKCONFIGURATIONDIALOG_HPP
#define JOYSTICKCONFIGURATIONDIALOG_HPP

#include <QDialog>

#include "JoystickConfiguration.hpp"

class QCheckBox;
class QComboBox;
class QLabel;
class QSlider;
class JoystickTestWidget;

class JoystickConfigurationDialog final : public QDialog
{
public:
    JoystickConfigurationDialog(JoystickConfigurations configurations,
                                const JoystickSnapshot& snapshot,
                                QWidget *parent = nullptr);

    JoystickConfigurations joystick_configurations();
    void set_joystick_snapshot(const JoystickSnapshot& snapshot);

private:
    JoystickConfigurations configurations;
    JoystickSnapshot snapshot;
    int current_port = 0;
    bool updating = false;
    QComboBox *port_combo;
    QCheckBox *enabled_check;
    QComboBox *device_combo;
    QLabel *device_status;
    QComboBox *horizontal_axis_combo;
    QComboBox *vertical_axis_combo;
    QCheckBox *invert_horizontal_check;
    QCheckBox *invert_vertical_check;
    QSlider *horizontal_dead_zone_slider;
    QSlider *vertical_dead_zone_slider;
    QLabel *horizontal_dead_zone_value;
    QLabel *vertical_dead_zone_value;
    QComboBox *fire_1_combo;
    QComboBox *fire_2_combo;
    JoystickTestWidget *test_widget;

    void store_current_port();
    void load_current_port();
    void rebuild_devices();
    void rebuild_controls_for_device();
    const JoystickDeviceState *selected_device() const;
    void update_enabled_state();
    void update_test();
};

#endif // JOYSTICKCONFIGURATIONDIALOG_HPP
