#ifndef EMULATIONSPEEDDIALOG_HPP
#define EMULATIONSPEEDDIALOG_HPP

#include <QDialog>

#include "EmulationTypes.hpp"

#include <functional>

class QCheckBox;
class QSlider;
class QSpinBox;

class EmulationSpeedDialog final : public QDialog
{
public:
    using PreviewCallback =
        std::function<void(const EmulationSpeedSettings&)>;

    explicit EmulationSpeedDialog(
        const EmulationSpeedSettings& settings,
        PreviewCallback preview_callback,
        QWidget *parent = nullptr);

    const EmulationSpeedSettings& emulation_speed_settings() const;

private:
    EmulationSpeedSettings settings;
    PreviewCallback preview_callback;
    QSlider *speed_slider;
    QSpinBox *speed_value;
    QCheckBox *insane_mode;

    void set_settings(const EmulationSpeedSettings& new_settings,
                      bool preview);
    void update_settings(bool preview = true);
};

#endif // EMULATIONSPEEDDIALOG_HPP
