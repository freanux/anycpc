#include "MonitorSettingsDialog.hpp"

#include "CRTC.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QTabWidget>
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
    auto *monitor_layout = new QFormLayout(monitor_frame);
    brightness = add_control(
        monitor_layout, tr("Brightness"), -50.0, 50.0, 1.0, 0, tr("%"));
    contrast = add_control(
        monitor_layout, tr("Contrast"), -100.0, 100.0, 1.0, 0, tr("%"));
    vertical_hold = add_control(
        monitor_layout, tr("V-hold"), -45.0, 85.0, 1.0, 0);
    settings_layout->addWidget(monitor_frame, 0, 0);

    auto *picture_frame = new QGroupBox(tr("Picture"), this);
    auto *picture_layout = new QFormLayout(picture_frame);
    rgb_shift = add_control(
        picture_layout, tr("RGB shift"),
        0.0, 2.0, 0.01, 2, tr(" px"));
    monitor_snow = add_control(
        picture_layout, tr("Snow"),
        0.0, 25.0, 0.1, 1, tr("%"));
    settings_layout->addWidget(picture_frame, 0, 1);

    auto *distortion_frame = new QGroupBox(tr("Distortion"), this);
    auto *distortion_layout = new QFormLayout(distortion_frame);
    long_wave_distortion = add_control(
        distortion_layout, tr("Long wave"), 0.0, 2.0, 0.001, 3);
    short_wave_distortion = add_control(
        distortion_layout, tr("Short wave"), 0.0, 2.0, 0.001, 3);
    settings_layout->addWidget(distortion_frame, 1, 0);

    auto *geometry_frame = new QGroupBox(tr("Geometry"), this);
    auto *geometry_layout = new QFormLayout(geometry_frame);
    curvature = add_control(
        geometry_layout, tr("Curvature"),
        0.0, 100.0, 1.0, 0, tr("%"));
    border_rounding = add_control(
        geometry_layout, tr("Border rounding"),
        0.5, 100.0, 0.1, 1, tr("%"));
    corner_smoothness = add_control(
        geometry_layout, tr("Corner smooth"),
        50.0, 360.0, 1.0, 0);
    settings_layout->addWidget(geometry_frame, 1, 1);

    phosphor_persistence = new QCheckBox(tr("Phosphor Persistence"), this);
    connect(phosphor_persistence, &QCheckBox::toggled, this,
            [this] { update_settings(); });
    settings_layout->addWidget(phosphor_persistence, 2, 0, 1, 2);
    settings_layout->setColumnStretch(0, 1);
    settings_layout->setColumnStretch(1, 1);
    settings_layout->setRowStretch(3, 1);

    auto *tabs = new QTabWidget(this);
    auto *general = new QWidget(tabs);
    general->setLayout(settings_layout);
    tabs->addTab(general, tr("General"));
    auto *ctm = new QWidget(tabs);
    auto *ctm_layout = new QFormLayout(ctm);
    const std::array labels{
        tr("Raster width (mm)"), tr("Raster height (mm)"),
        tr("Horizontal RGB group pitch (mm)"), tr("Vertical repeat pitch (mm)"),
        tr("Element width / group pitch"), tr("Element height / vertical pitch"),
        tr("Vertical neighbour offset / pitch"), tr("Mask strength"),
        tr("Linear white level"),
        tr("Gaussian FWHM / line spacing")
    };
    static_assert(labels.size() == CtmMaskParameters.size());
    for (size_t i = 0; i < CtmMaskParameters.size(); ++i) {
        const auto& parameter = CtmMaskParameters[i];
        const int decimals = parameter.step < 0.01 ? 3 : parameter.step < 1.0 ? 2 : 0;
        ctm_controls[i] = add_control(ctm_layout, labels[i], parameter.minimum,
                                      parameter.maximum, parameter.step, decimals);
    }
    ctm_raster_bypass = new QCheckBox(tr("Raster bypass"), ctm);
    ctm_layout->addRow(ctm_raster_bypass);
    connect(ctm_raster_bypass, &QCheckBox::toggled, this, [this] { update_settings(); });
    tabs->addTab(ctm, tr("CTM phosphors"));

    auto *gt = new QWidget(tabs);
    auto *gt_layout = new QFormLayout(gt);
    scanline_intensity = add_control(
        gt_layout, tr("Raster modulation"), 0.0, 100.0, 0.1, 1, tr("%"));
    gt_beam_fwhm = add_control(
        gt_layout, tr("Beam width / line spacing"), GtBeamFwhmMin, GtBeamFwhmMax, 0.01, 2);
    auto *gt_scope = new QLabel(tr("Applies to Green, Greyscale and Amber monitor profiles."), gt);
    gt_scope->setWordWrap(true);
    gt_layout->addRow(gt_scope);
    tabs->addTab(gt, tr("GT raster"));

    auto *aperture = new QWidget(tabs);
    auto *aperture_layout = new QFormLayout(aperture);
    gt_aperture_width = add_control(aperture_layout, tr("GT65 reference width"), 1, CRTC::VideoWidth, 1, 0, tr(" dots"));
    gt_aperture_center = add_control(aperture_layout, tr("GT65 reference center X"), 0, CRTC::VideoWidth, 0.5, 1, tr(" dots"));
    ctm_aperture_width = add_control(aperture_layout, tr("CTM640 reference width"), 1, CRTC::VideoWidth, 1, 0, tr(" dots"));
    ctm_aperture_center = add_control(aperture_layout, tr("CTM640 reference center X"), 0, CRTC::VideoWidth, 0.5, 1, tr(" dots"));
    full_width = new QCheckBox(tr("Full-width reference (768 dots)"), aperture);
    connect(full_width, &QCheckBox::toggled, this, [this] { update_settings(); });
    aperture_layout->addRow(full_width);
    gt_reference_aspect = new QCheckBox(tr("GT65 reference aspect (2.3% narrower)"), aperture);
    connect(gt_reference_aspect, &QCheckBox::toggled, this, [this] { update_settings(); });
    aperture_layout->addRow(gt_reference_aspect);
    tabs->addTab(aperture, tr("Aperture"));
    dialog_layout->addWidget(tabs);

    // Use the active style's spin-box widths, which account for formatted
    // endpoints, suffixes, and the arrow buttons even before values are loaded.
    const auto numbers = tabs->findChildren<QDoubleSpinBox *>();
    int number_width = 0;
    for (const auto *number : numbers) {
        number_width = std::max(number_width, number->sizeHint().width());
    }
    for (auto *number : numbers) {
        number->setFixedWidth(number_width);
    }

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
    QFormLayout *layout, const QString& title,
    double minimum, double maximum, double step,
    int decimals, const QString& suffix)
{
    auto *panel = new QWidget(this);
    auto *row = new QHBoxLayout(panel);
    row->setContentsMargins(0, 0, 0, 0);
    auto *slider = new QSlider(Qt::Horizontal, panel);
    slider->setAccessibleName(title);
    slider->setRange(static_cast<int>(std::lround(minimum / step)),
                     static_cast<int>(std::lround(maximum / step)));
    row->addWidget(slider, 1);

    auto *value = new QDoubleSpinBox(panel);
    value->setAccessibleName(title);
    value->setDecimals(decimals);
    value->setRange(minimum, maximum);
    value->setSingleStep(step);
    value->setSuffix(suffix);
    value->setAlignment(Qt::AlignRight);
    row->addWidget(value);
    layout->addRow(title, panel);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    connect(slider, &QSlider::valueChanged, value,
            [value, step](int slider_value) { value->setValue(slider_value * step); });
    connect(value, &QDoubleSpinBox::valueChanged, this, [this, slider, step](double number) {
        // A typed value can be more precise than one slider step.
        const QSignalBlocker blocker(slider);
        slider->setValue(static_cast<int>(std::lround(number / step)));
        update_settings();
    });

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
    set_control(gt_beam_fwhm, new_settings.gt_beam_fwhm);
    set_control(gt_aperture_width, new_settings.aperture.gt.width);
    set_control(gt_aperture_center, new_settings.aperture.gt.center);
    set_control(ctm_aperture_width, new_settings.aperture.ctm.width);
    set_control(ctm_aperture_center, new_settings.aperture.ctm.center);
    const QSignalBlocker full_width_blocker(full_width);
    full_width->setChecked(new_settings.aperture.full_width);
    const QSignalBlocker gt_aspect_blocker(gt_reference_aspect);
    gt_reference_aspect->setChecked(new_settings.aperture.gt_reference_aspect);
    const QSignalBlocker phosphor_blocker(phosphor_persistence);
    phosphor_persistence->setChecked(new_settings.phosphor_persistence);
    for (size_t i = 0; i < CtmMaskParameters.size(); ++i) {
        set_control(ctm_controls[i], new_settings.ctm_mask.*CtmMaskParameters[i].value);
    }
    const QSignalBlocker raster_blocker(ctm_raster_bypass);
    ctm_raster_bypass->setChecked(new_settings.ctm_mask.raster_bypass);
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
    settings.aperture.gt = {static_cast<int>(gt_aperture_width.value->value()),
                            static_cast<float>(gt_aperture_center.value->value())};
    settings.aperture.ctm = {static_cast<int>(ctm_aperture_width.value->value()),
                             static_cast<float>(ctm_aperture_center.value->value())};
    settings.aperture.full_width = full_width->isChecked();
    settings.aperture.gt_reference_aspect = gt_reference_aspect->isChecked();
    settings.gt_beam_fwhm = static_cast<float>(gt_beam_fwhm.value->value());
    settings.ctm_mask.raster_bypass = ctm_raster_bypass->isChecked();
    for (size_t i = 0; i < CtmMaskParameters.size(); ++i) {
        settings.ctm_mask.*CtmMaskParameters[i].value = static_cast<float>(ctm_controls[i].value->value());
    }

    if (preview && preview_callback) {
        preview_callback(settings);
    }
}
