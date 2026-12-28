#ifndef MONITORSETTINGSDIALOG_HPP
#define MONITORSETTINGSDIALOG_HPP

#include <QDialog>
#include <QString>

#include "EmulationTypes.hpp"

#include <functional>

class QFormLayout;
class QCheckBox;
class QDoubleSpinBox;
class QSlider;

class MonitorSettingsDialog final : public QDialog
{
public:
    using PreviewCallback = std::function<void(const MonitorSettings&)>;

    explicit MonitorSettingsDialog(const MonitorSettings& settings,
                                   PreviewCallback preview_callback,
                                   QWidget *parent = nullptr);

    const MonitorSettings& monitor_settings() const;

private:
    struct Control {
        QSlider *slider;
        QDoubleSpinBox *value;
        double step;
    };

    MonitorSettings settings;
    PreviewCallback preview_callback;
    Control brightness;
    Control contrast;
    Control vertical_hold;
    Control scanline_intensity;
    Control rgb_shift;
    Control monitor_snow;
    Control long_wave_distortion;
    Control short_wave_distortion;
    Control curvature;
    Control border_rounding;
    Control corner_smoothness;
    Control gt_beam_fwhm;
    QCheckBox *phosphor_persistence;
    QCheckBox *full_width;
    QCheckBox *gt_reference_aspect;
    QCheckBox *ctm_raster_bypass;
    Control gt_aperture_width;
    Control gt_aperture_center;
    Control ctm_aperture_width;
    Control ctm_aperture_center;
    std::array<Control, CtmMaskParameters.size()> ctm_controls{};

    Control add_control(QFormLayout *layout, const QString& title,
                        double minimum, double maximum, double step,
                        int decimals, const QString& suffix = {});
    void set_controls(const MonitorSettings& new_settings, bool preview);
    void update_settings(bool preview = true);
};

#endif // MONITORSETTINGSDIALOG_HPP
