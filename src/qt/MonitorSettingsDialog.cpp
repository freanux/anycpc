#include "MonitorSettingsDialog.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <utility>

MonitorSettingsDialog::MonitorSettingsDialog(
    const MonitorSettings& settings,
    PreviewCallback preview_callback,
    QWidget *parent)
    : QDialog(parent)
    , settings(settings)
    , preview_callback(std::move(preview_callback))
{
    setWindowTitle(tr("Monitor settings"));

    auto *dialog_layout = new QVBoxLayout(this);

    auto *settings_layout = new QGridLayout;

    auto *monitor_frame = new QGroupBox(tr("Monitor"), this);
    auto *monitor_layout = new QHBoxLayout(monitor_frame);
    brightness = add_control(
        monitor_layout, tr("brightness"), -50.0, 50.0, 1.0, 0, tr("%"));
    contrast = add_control(
        monitor_layout, tr("contrast"), -100.0, 100.0, 1.0, 0, tr("%"));
    vertical_hold = add_control(
        monitor_layout, tr("V-hold"), -45.0, 85.0, 1.0, 0);
    settings_layout->addWidget(monitor_frame, 0, 0);

    auto *picture_frame = new QGroupBox(tr("Picture"), this);
    auto *picture_layout = new QHBoxLayout(picture_frame);
    scanline_intensity = add_control(
        picture_layout, tr("scanline intensity"),
        0.0, 100.0, 0.1, 1, tr("%"));
    rgb_shift = add_control(
        picture_layout, tr("RGB shift"),
        0.0, 2.0, 0.01, 2, tr(" px"));
    monitor_snow = add_control(
        picture_layout, tr("snow"),
        0.0, 25.0, 0.1, 1, tr("%"));
    settings_layout->addWidget(picture_frame, 0, 1);

    auto *distortion_frame = new QGroupBox(tr("Distortion"), this);
    auto *distortion_layout = new QHBoxLayout(distortion_frame);
    long_wave_distortion = add_control(
        distortion_layout, tr("long wave"), 0.0, 2.0, 0.001, 3);
    short_wave_distortion = add_control(
        distortion_layout, tr("short wave"), 0.0, 2.0, 0.001, 3);
    settings_layout->addWidget(distortion_frame, 1, 0);

    auto *geometry_frame = new QGroupBox(tr("Geometry"), this);
    auto *geometry_layout = new QHBoxLayout(geometry_frame);
    curvature = add_control(
        geometry_layout, tr("curvature"),
        0.0, 100.0, 1.0, 0, tr("%"));
    border_rounding = add_control(
        geometry_layout, tr("border rounding"),
        0.5, 100.0, 0.1, 1, tr("%"));
    corner_smoothness = add_control(
        geometry_layout, tr("corner smooth"),
        50.0, 360.0, 1.0, 0);
    settings_layout->addWidget(geometry_frame, 1, 1);

    phosphor_persistence = new QCheckBox(tr("Phosphor Persistence"), this);
    connect(phosphor_persistence, &QCheckBox::toggled, this,
            [this] { update_settings(); });
    settings_layout->addWidget(phosphor_persistence, 2, 0, 1, 2);

    dialog_layout->addLayout(settings_layout);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton *reset = buttons->addButton(
        tr("Reset"), QDialogButtonBox::ResetRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(reset, &QPushButton::clicked, this, [this] {
        set_controls(MonitorSettings{}, true);
    });
    dialog_layout->addWidget(buttons);

    set_controls(settings, false);
}

const MonitorSettings& MonitorSettingsDialog::monitor_settings() const
{
    return settings;
}

MonitorSettingsDialog::Control MonitorSettingsDialog::add_control(
    QHBoxLayout *layout, const QString& title,
    double minimum, double maximum, double step,
    int decimals, const QString& suffix)
{
    auto *panel = new QWidget(this);
    auto *panel_layout = new QVBoxLayout(panel);
    panel_layout->setContentsMargins(6, 2, 6, 2);

    auto *label = new QLabel(title, panel);
    label->setAlignment(Qt::AlignCenter);
    panel_layout->addWidget(label);

    auto *slider = new QSlider(Qt::Vertical, panel);
    const int slider_minimum = static_cast<int>(std::lround(minimum / step));
    const int slider_maximum = static_cast<int>(std::lround(maximum / step));
    slider->setRange(slider_minimum, slider_maximum);
    slider->setMinimumHeight(100);
    slider->setTickPosition(QSlider::TicksBothSides);
    slider->setTickInterval(
        std::max(1, (slider_maximum - slider_minimum) / 10));
    panel_layout->addWidget(slider, 1, Qt::AlignHCenter);

    auto *value = new QDoubleSpinBox(panel);
    value->setRange(minimum, maximum);
    value->setDecimals(decimals);
    value->setSingleStep(step);
    value->setSuffix(suffix);
    value->setAlignment(Qt::AlignCenter);
    panel_layout->addWidget(value);

    layout->addWidget(panel, 1);

    connect(slider, &QSlider::valueChanged, value,
            [value, step](int slider_value) {
                value->setValue(slider_value * step);
            });
    connect(value, &QDoubleSpinBox::valueChanged, slider,
            [slider, step](double value) {
                slider->setValue(
                    static_cast<int>(std::lround(value / step)));
            });
    connect(slider, &QSlider::valueChanged, this,
            [this] { update_settings(); });

    return {slider, value, step};
}

void MonitorSettingsDialog::set_controls(
    const MonitorSettings& new_settings, bool preview)
{
    const auto set_control = [](Control& control, double value) {
        const QSignalBlocker slider_blocker(control.slider);
        const QSignalBlocker value_blocker(control.value);
        control.slider->setValue(
            static_cast<int>(std::lround(value / control.step)));
        control.value->setValue(value);
    };

    set_control(brightness, new_settings.brightness * 100.0);
    set_control(contrast, (new_settings.contrast - 1.0) * 100.0);
    set_control(vertical_hold, new_settings.vertical_hold);
    set_control(scanline_intensity,
                new_settings.scanline_intensity * 100.0);
    set_control(rgb_shift, new_settings.rgb_shift);
    set_control(monitor_snow, new_settings.monitor_snow * 100.0);
    set_control(long_wave_distortion,
                new_settings.long_wave_distortion);
    set_control(short_wave_distortion,
                new_settings.short_wave_distortion);
    set_control(curvature, new_settings.curvature * 100.0);
    set_control(border_rounding, new_settings.border_rounding * 100.0);
    set_control(corner_smoothness, new_settings.corner_smoothness);
    const QSignalBlocker phosphor_blocker(phosphor_persistence);
    phosphor_persistence->setChecked(new_settings.phosphor_persistence);
    update_settings(preview);
}

void MonitorSettingsDialog::update_settings(bool preview)
{
    settings.brightness =
        static_cast<float>(brightness.value->value() / 100.0);
    settings.contrast =
        static_cast<float>(1.0 + contrast.value->value() / 100.0);
    settings.vertical_hold =
        static_cast<int>(std::lround(vertical_hold.value->value()));
    settings.scanline_intensity =
        static_cast<float>(scanline_intensity.value->value() / 100.0);
    settings.rgb_shift = static_cast<float>(rgb_shift.value->value());
    settings.monitor_snow =
        static_cast<float>(monitor_snow.value->value() / 100.0);
    settings.long_wave_distortion =
        static_cast<float>(long_wave_distortion.value->value());
    settings.short_wave_distortion =
        static_cast<float>(short_wave_distortion.value->value());
    settings.curvature =
        static_cast<float>(curvature.value->value() / 100.0);
    settings.border_rounding =
        static_cast<float>(border_rounding.value->value() / 100.0);
    settings.corner_smoothness =
        static_cast<float>(corner_smoothness.value->value());
    settings.phosphor_persistence = phosphor_persistence->isChecked();

    if (preview && preview_callback) {
        preview_callback(settings);
    }
}
