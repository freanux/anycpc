#include "EmulationSpeedDialog.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace {

constexpr int MinimumSpeedPercent = 25;
constexpr int MaximumSpeedPercent = 500;

}

EmulationSpeedDialog::EmulationSpeedDialog(
    const EmulationSpeedSettings& settings,
    PreviewCallback preview_callback,
    QWidget *parent)
    : QDialog(parent)
    , settings(settings)
    , preview_callback(std::move(preview_callback))
    , speed_slider(new QSlider(Qt::Horizontal, this))
    , speed_value(new QSpinBox(this))
    , insane_mode(new QCheckBox(tr("Insane mode (unthrottled)"), this))
{
    setWindowTitle(tr("Emulation speed"));

    auto *layout = new QVBoxLayout(this);
    auto *speed_layout = new QHBoxLayout;
    speed_layout->addWidget(new QLabel(tr("Speed:"), this));

    speed_slider->setRange(MinimumSpeedPercent, MaximumSpeedPercent);
    speed_slider->setSingleStep(1);
    speed_slider->setPageStep(25);
    speed_slider->setTickPosition(QSlider::TicksBelow);
    speed_slider->setTickInterval(25);
    speed_slider->setMinimumWidth(320);
    speed_layout->addWidget(speed_slider, 1);

    speed_value->setRange(MinimumSpeedPercent, MaximumSpeedPercent);
    speed_value->setSingleStep(1);
    speed_value->setSuffix(tr("%"));
    speed_value->setAlignment(Qt::AlignRight);
    speed_layout->addWidget(speed_value);
    layout->addLayout(speed_layout);

    connect(speed_slider, &QSlider::valueChanged,
            speed_value, &QSpinBox::setValue);
    connect(speed_value, &QSpinBox::valueChanged,
            speed_slider, &QSlider::setValue);
    connect(speed_value, &QSpinBox::valueChanged,
            this, [this] { update_settings(); });

    connect(insane_mode, &QCheckBox::toggled, this, [this](bool enabled) {
        speed_slider->setEnabled(!enabled);
        speed_value->setEnabled(!enabled);
        update_settings();
    });
    layout->addWidget(insane_mode);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton *reset = buttons->addButton(
        tr("100%"), QDialogButtonBox::ResetRole);
    connect(reset, &QPushButton::clicked, this, [this] {
        set_settings(EmulationSpeedSettings{}, true);
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    set_settings(settings, false);
    layout->setSizeConstraint(QLayout::SetFixedSize);
}

const EmulationSpeedSettings&
EmulationSpeedDialog::emulation_speed_settings() const
{
    return settings;
}

void EmulationSpeedDialog::set_settings(
    const EmulationSpeedSettings& new_settings, bool preview)
{
    const QSignalBlocker slider_blocker(speed_slider);
    const QSignalBlocker value_blocker(speed_value);
    const QSignalBlocker insane_blocker(insane_mode);
    speed_value->setValue(std::clamp(
        new_settings.percent, MinimumSpeedPercent, MaximumSpeedPercent));
    speed_slider->setValue(speed_value->value());
    insane_mode->setChecked(new_settings.insane_mode);
    speed_slider->setEnabled(!new_settings.insane_mode);
    speed_value->setEnabled(!new_settings.insane_mode);
    update_settings(preview);
}

void EmulationSpeedDialog::update_settings(bool preview)
{
    settings.percent = speed_value->value();
    settings.insane_mode = insane_mode->isChecked();
    if (preview && preview_callback) preview_callback(settings);
}
