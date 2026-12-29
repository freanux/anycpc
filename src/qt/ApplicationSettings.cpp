#include "ApplicationSettings.hpp"
#include "Resources.hpp"

#include <QDebug>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

QString disk_key(int drive)
{
    return drive == 0 ? QStringLiteral("media/disc_a")
                      : QStringLiteral("media/disc_b");
}

QString disk_write_protected_key(int drive)
{
    return disk_key(drive) + QStringLiteral("_write_protected");
}

QString rom_key(int index)
{
    if (index == 0) return QStringLiteral("roms/lower");
    return QStringLiteral("roms/upper_%1")
        .arg(index - 1, 2, 16, QLatin1Char('0'));
}

QString model_name(ModelType model)
{
    switch (model) {
        case ModelType::CPC464: return QStringLiteral("464");
        case ModelType::CPC664: return QStringLiteral("664");
        case ModelType::CPC6128: return QStringLiteral("6128");
        case ModelType::Custom: return QStringLiteral("custom");
    }
    return QStringLiteral("custom");
}

}

ApplicationSettings::ApplicationSettings()
    : settings(configuration_file_path(), QSettings::IniFormat)
{
    qInfo() << "Configuration:" << settings.fileName();
}

uint16_t ApplicationSettings::gdb_port() const
{
    constexpr uint16_t default_port = 9000;
    bool valid;
    const auto port = settings.value(QStringLiteral("gdb/port"), default_port).toUInt(&valid);
    return valid && port >= 1 && port <= 65535 ? static_cast<uint16_t>(port) : default_port;
}

void ApplicationSettings::set_gdb_port(uint16_t port)
{
    settings.setValue(QStringLiteral("gdb/port"), port);
    settings.sync();
}

QString ApplicationSettings::configuration_file_path()
{
    const QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (!QDir().mkpath(directory)) {
        throw std::runtime_error(
            QStringLiteral("Cannot create configuration directory %1").arg(directory).toStdString());
    }

    return QDir(directory).filePath(QStringLiteral("anycpc.conf"));
}

MediaSource ApplicationSettings::media_source(const QString& key) const
{
    return {
        settings.value(key + QStringLiteral("_file")).toString().toUtf8().toStdString(),
        settings.value(key + QStringLiteral("_member")).toString().toUtf8().toStdString()
    };
}

void ApplicationSettings::set_media_source(const QString& key,
                                            const MediaSource& source)
{
    const QString file = key + QStringLiteral("_file");
    const QString member = key + QStringLiteral("_member");
    settings.remove(file);
    settings.remove(member);
    if (!source.is_empty()) {
        settings.setValue(file, QString::fromUtf8(source.filename.c_str()));
        if (source.is_archive_member()) {
            settings.setValue(member,
                              QString::fromUtf8(source.archive_member.c_str()));
        }
    }
    settings.sync();
}

MediaSource ApplicationSettings::disk_source(int drive) const
{
    return media_source(disk_key(drive));
}

void ApplicationSettings::set_disk_source(int drive, const MediaSource& source)
{
    set_media_source(disk_key(drive), source);
}

QString ApplicationSettings::disk_directory(int drive) const
{
    return settings.value(
        disk_key(drive) + QStringLiteral("_last_directory")).toString();
}

void ApplicationSettings::set_disk_directory(int drive,
                                             const QString& directory)
{
    settings.setValue(
        disk_key(drive) + QStringLiteral("_last_directory"), directory);
    settings.sync();
}

bool ApplicationSettings::disk_write_protected(int drive) const
{
    return settings.value(disk_write_protected_key(drive), false).toBool();
}

void ApplicationSettings::set_disk_write_protected(int drive, bool enabled)
{
    settings.setValue(disk_write_protected_key(drive), enabled);
    settings.sync();
}

MediaSource ApplicationSettings::tape_source() const
{
    return media_source(QStringLiteral("media/tape"));
}

void ApplicationSettings::set_tape_source(const MediaSource& source)
{
    set_media_source(QStringLiteral("media/tape"), source);
}

QString ApplicationSettings::tape_directory() const
{
    return settings.value(
        QStringLiteral("media/tape_last_directory")).toString();
}

void ApplicationSettings::set_tape_directory(const QString& directory)
{
    settings.setValue(QStringLiteral("media/tape_last_directory"), directory);
    settings.sync();
}

QString ApplicationSettings::printer_output_file() const
{
    return settings.value(QStringLiteral("printer/output_file")).toString();
}

void ApplicationSettings::set_printer_output_file(const QString& filename)
{
    settings.setValue(QStringLiteral("printer/output_file"), filename);
    settings.sync();
}

QString ApplicationSettings::printer_directory() const
{
    return settings.value(QStringLiteral("printer/last_directory")).toString();
}

void ApplicationSettings::set_printer_directory(const QString& directory)
{
    settings.setValue(QStringLiteral("printer/last_directory"), directory);
    settings.sync();
}

bool ApplicationSettings::printer_online() const
{
    return settings.value(QStringLiteral("printer/online"), false).toBool();
}

void ApplicationSettings::set_printer_online(bool enabled)
{
    settings.setValue(QStringLiteral("printer/online"), enabled);
    settings.sync();
}

bool ApplicationSettings::digiblaster_enabled() const
{
    return settings.value(QStringLiteral("printer/digiblaster"), true).toBool();
}

void ApplicationSettings::set_digiblaster_enabled(bool enabled)
{
    settings.setValue(QStringLiteral("printer/digiblaster"), enabled);
    settings.sync();
}

ModelType ApplicationSettings::model_type() const
{
    const QString key = QStringLiteral("emulation/model");
    if (settings.contains(key)) {
        const QString saved = settings.value(key).toString();
        for (ModelType model : StandardCpcModels) {
            if (saved == model_name(model)) return model;
        }
        return ModelType::Custom;
    }

    const auto saved_roms = rom_sources();
    const ModelType model = matching_cpc_model(saved_roms, memory_size());
    if (model != ModelType::Custom && saved_roms == model_rom_sources(model)) return model;
    return ModelType::Custom;
}

void ApplicationSettings::set_model_type(ModelType model)
{
    const QString key = QStringLiteral("emulation/model");
    const QString name = model_name(model);
    if (settings.value(key).toString() != name) {
        settings.setValue(key, name);
        settings.sync();
    }
}

MachineConfiguration ApplicationSettings::machine_configuration(ModelType model) const
{
    if (model == ModelType::Custom) return {model, rom_sources(), memory_size()};
    return model_configuration(model);
}

void ApplicationSettings::set_custom_configuration(const MachineConfiguration& configuration)
{
    write_rom_sources(configuration.roms);
    write_memory_size(configuration.memory);
    settings.setValue(QStringLiteral("emulation/model"), model_name(ModelType::Custom));
    settings.sync();
}

std::array<RomSource, 17> ApplicationSettings::rom_sources() const
{
    const auto& built_in_roms = Resources::built_in_roms();
    const auto defaults = model_rom_sources(DefaultCpcModel);
    std::array<RomSource, 17> result;
    for (int index = 0; index < static_cast<int>(result.size()); ++index) {
        const QString key = rom_key(index);
        const RomSource& fallback = defaults[index];
        const QString default_kind = fallback.type == RomSourceType::BuiltIn
            ? QStringLiteral("built_in") : QStringLiteral("empty");
        const QString kind = settings.value(key + QStringLiteral("_kind"),
                                            default_kind).toString();
        const QString default_name = QString::fromUtf8(fallback.name.c_str());
        const QString name = settings.value(key + QStringLiteral("_file"),
                                            default_name).toString();

        if (kind == QStringLiteral("built_in")) {
            const auto resource = name.toUtf8().toStdString();
            if (std::binary_search(built_in_roms.begin(), built_in_roms.end(), resource)) {
                result[index] = {RomSourceType::BuiltIn, resource};
            } else if (std::binary_search(built_in_roms.begin(), built_in_roms.end(), fallback.name)) {
                result[index] = fallback;
            }
        } else if (kind == QStringLiteral("file")) {
            result[index] = {RomSourceType::File,
                             name.toUtf8().toStdString()};
        }
    }
    return result;
}

void ApplicationSettings::write_rom_sources(
    const std::array<RomSource, 17>& sources)
{
    for (int index = 0; index < static_cast<int>(sources.size()); ++index) {
        const QString key = rom_key(index);
        QString kind = QStringLiteral("empty");
        if (sources[index].type == RomSourceType::BuiltIn) {
            kind = QStringLiteral("built_in");
        } else if (sources[index].type == RomSourceType::File) {
            kind = QStringLiteral("file");
        }
        settings.setValue(key + QStringLiteral("_kind"), kind);
        if (sources[index].is_empty()) {
            settings.remove(key + QStringLiteral("_file"));
        } else {
            settings.setValue(key + QStringLiteral("_file"),
                              QString::fromUtf8(sources[index].name.c_str()));
        }
    }
}

QString ApplicationSettings::rom_directory() const
{
    return settings.value(QStringLiteral("roms/last_directory")).toString();
}

void ApplicationSettings::set_rom_directory(const QString& directory)
{
    if (!directory.isEmpty()) {
        settings.setValue(QStringLiteral("roms/last_directory"), directory);
        settings.sync();
    }
}

KeyboardConfiguration ApplicationSettings::keyboard_configuration() const
{
    KeyboardConfiguration result = default_keyboard_configuration();
    const QString layout = settings.value(QStringLiteral("keyboard/layout"),
                                           QStringLiteral("qwerty")).toString();
    result.layout = layout == QStringLiteral("azerty")
        ? KeyboardLayout::Azerty : KeyboardLayout::Qwerty;

    if (!settings.contains(QStringLiteral("keyboard/mapping_json"))) {
        return result;
    }

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(
        settings.value(QStringLiteral("keyboard/mapping_json")).toByteArray(),
        &error);
    if (error.error != QJsonParseError::NoError || !document.isArray()) {
        return result;
    }

    result.mapping = {};
    for (const QJsonValue& value : document.array()) {
        const QJsonObject entry = value.toObject();
        const int cpc_key = entry.value(QStringLiteral("cpc")).toInt(-1);
        const int layer = entry.value(QStringLiteral("layer")).toInt(-1);
        const int alternative = entry.value(QStringLiteral("alternative")).toInt(-1);
        const int scan_code = entry.value(QStringLiteral("scan_code")).toInt(0);
        if (cpc_key < 0 || cpc_key >= static_cast<int>(result.mapping.size()) ||
            layer < 0 || layer > 1 || alternative < 0 || alternative > 1 ||
            scan_code <= 0) {
            continue;
        }
        result.mapping[cpc_key][layer][alternative] = {
            static_cast<std::uint32_t>(scan_code),
            entry.value(QStringLiteral("name")).toString().toUtf8().toStdString()
        };
    }
    return result;
}

void ApplicationSettings::set_keyboard_configuration(
    const KeyboardConfiguration& configuration)
{
    settings.setValue(QStringLiteral("keyboard/layout"),
                      configuration.layout == KeyboardLayout::Azerty
                          ? QStringLiteral("azerty") : QStringLiteral("qwerty"));
    QJsonArray entries;
    for (int cpc_key = 0;
         cpc_key < static_cast<int>(configuration.mapping.size()); ++cpc_key) {
        for (int layer = 0; layer < 2; ++layer) {
            for (int alternative = 0; alternative < 2; ++alternative) {
                const HostKey& key =
                    configuration.mapping[cpc_key][layer][alternative];
                if (!key.is_assigned()) continue;
                QJsonObject entry;
                entry.insert(QStringLiteral("cpc"), cpc_key);
                entry.insert(QStringLiteral("layer"), layer);
                entry.insert(QStringLiteral("alternative"), alternative);
                entry.insert(QStringLiteral("scan_code"),
                             static_cast<int>(key.scan_code));
                entry.insert(QStringLiteral("name"),
                             QString::fromUtf8(key.name.c_str()));
                entries.append(entry);
            }
        }
    }
    settings.setValue(QStringLiteral("keyboard/mapping_json"),
                      QJsonDocument(entries).toJson(QJsonDocument::Compact));
    settings.sync();
}

JoystickConfigurations ApplicationSettings::joystick_configurations() const
{
    JoystickConfigurations result;
    const QJsonDocument document = QJsonDocument::fromJson(
        settings.value(QStringLiteral("joystick/configuration_json")).toByteArray());
    if (!document.isArray()) return result;

    for (const QJsonValue& value : document.array()) {
        const QJsonObject object = value.toObject();
        const int port = object.value(QStringLiteral("port")).toInt(-1);
        if (port < 0 || port >= static_cast<int>(result.size())) continue;
        JoystickConfiguration& configuration = result[port];
        configuration.enabled = object.value(QStringLiteral("enabled")).toBool(false);
        configuration.device_guid = object.value(QStringLiteral("device_guid"))
                                        .toString().toUtf8().toStdString();
        configuration.device_occurrence =
            std::max(0, object.value(QStringLiteral("device_occurrence")).toInt(0));
        configuration.horizontal_axis =
            std::max(0, object.value(QStringLiteral("horizontal_axis")).toInt(0));
        configuration.vertical_axis =
            std::max(0, object.value(QStringLiteral("vertical_axis")).toInt(1));
        configuration.invert_horizontal =
            object.value(QStringLiteral("invert_horizontal")).toBool(false);
        configuration.invert_vertical =
            object.value(QStringLiteral("invert_vertical")).toBool(false);
        configuration.dead_zone_horizontal = std::clamp(
            object.value(QStringLiteral("dead_zone_horizontal")).toInt(16000), 0, 32767);
        configuration.dead_zone_vertical = std::clamp(
            object.value(QStringLiteral("dead_zone_vertical")).toInt(16000), 0, 32767);
        configuration.fire_1_button =
            std::max(-1, object.value(QStringLiteral("fire_1_button")).toInt(0));
        configuration.fire_2_button =
            std::max(-1, object.value(QStringLiteral("fire_2_button")).toInt(1));
    }
    return result;
}

void ApplicationSettings::set_joystick_configurations(
    const JoystickConfigurations& configurations)
{
    QJsonArray array;
    for (int port = 0; port < static_cast<int>(configurations.size()); ++port) {
        const JoystickConfiguration& configuration = configurations[port];
        QJsonObject object;
        object.insert(QStringLiteral("port"), port);
        object.insert(QStringLiteral("enabled"), configuration.enabled);
        object.insert(QStringLiteral("device_guid"),
                      QString::fromUtf8(configuration.device_guid.c_str()));
        object.insert(QStringLiteral("device_occurrence"), configuration.device_occurrence);
        object.insert(QStringLiteral("horizontal_axis"), configuration.horizontal_axis);
        object.insert(QStringLiteral("vertical_axis"), configuration.vertical_axis);
        object.insert(QStringLiteral("invert_horizontal"), configuration.invert_horizontal);
        object.insert(QStringLiteral("invert_vertical"), configuration.invert_vertical);
        object.insert(QStringLiteral("dead_zone_horizontal"), configuration.dead_zone_horizontal);
        object.insert(QStringLiteral("dead_zone_vertical"), configuration.dead_zone_vertical);
        object.insert(QStringLiteral("fire_1_button"), configuration.fire_1_button);
        object.insert(QStringLiteral("fire_2_button"), configuration.fire_2_button);
        array.append(object);
    }
    settings.setValue(QStringLiteral("joystick/configuration_json"),
                      QJsonDocument(array).toJson(QJsonDocument::Compact));
    settings.sync();
}

MonitorType ApplicationSettings::monitor_type() const
{
    const QString value = settings.value(QStringLiteral("emulation/monitor")).toString();
    if (value == QStringLiteral("green")) return MonitorType::Green;
    if (value == QStringLiteral("grayscale")) return MonitorType::Grayscale;
    if (value == QStringLiteral("amber")) return MonitorType::Amber;
    return MonitorType::CtmColour;
}

void ApplicationSettings::set_monitor_type(MonitorType type)
{
    QString value;
    switch (type) {
        case MonitorType::Green: value = QStringLiteral("green"); break;
        case MonitorType::Grayscale: value = QStringLiteral("grayscale"); break;
        case MonitorType::Amber: value = QStringLiteral("amber"); break;
        case MonitorType::CtmColour: value = QStringLiteral("ctm_colour"); break;
    }
    settings.setValue(QStringLiteral("emulation/monitor"), value);
    settings.sync();
}

ComputerBrand ApplicationSettings::computer_brand() const
{
    const QString value = settings.value(QStringLiteral("emulation/computer_brand"),
                                         QStringLiteral("amstrad")).toString();
    if (value == QStringLiteral("isp")) return ComputerBrand::Isp;
    if (value == QStringLiteral("triumph")) return ComputerBrand::Triumph;
    if (value == QStringLiteral("saisho")) return ComputerBrand::Saisho;
    if (value == QStringLiteral("solavox")) return ComputerBrand::Solavox;
    if (value == QStringLiteral("awa")) return ComputerBrand::Awa;
    if (value == QStringLiteral("schneider")) return ComputerBrand::Schneider;
    if (value == QStringLiteral("orion")) return ComputerBrand::Orion;
    return ComputerBrand::Amstrad;
}

void ApplicationSettings::set_computer_brand(ComputerBrand brand)
{
    QString value;
    switch (brand) {
        case ComputerBrand::Isp: value = QStringLiteral("isp"); break;
        case ComputerBrand::Triumph: value = QStringLiteral("triumph"); break;
        case ComputerBrand::Saisho: value = QStringLiteral("saisho"); break;
        case ComputerBrand::Solavox: value = QStringLiteral("solavox"); break;
        case ComputerBrand::Awa: value = QStringLiteral("awa"); break;
        case ComputerBrand::Schneider: value = QStringLiteral("schneider"); break;
        case ComputerBrand::Orion: value = QStringLiteral("orion"); break;
        case ComputerBrand::Amstrad: value = QStringLiteral("amstrad"); break;
    }
    settings.setValue(QStringLiteral("emulation/computer_brand"), value);
    settings.sync();
}

MemorySize ApplicationSettings::memory_size() const
{
    const int kilobytes = settings.value(QStringLiteral("emulation/memory_kb"),
                                         128).toInt();
    if (kilobytes == 64) return MemorySize::K64;
    if (kilobytes == 576) return MemorySize::K576;
    return MemorySize::K128;
}

void ApplicationSettings::write_memory_size(MemorySize size)
{
    int kilobytes = 128;
    switch (size) {
        case MemorySize::K64: kilobytes = 64; break;
        case MemorySize::K128: kilobytes = 128; break;
        case MemorySize::K576: kilobytes = 576; break;
    }
    settings.setValue(QStringLiteral("emulation/memory_kb"), kilobytes);
}

CRTC::Type ApplicationSettings::crtc_type() const
{
    const int type = settings.value(QStringLiteral("emulation/crtc_type")).toInt();
    if (type == CRTC::TypeUM684R) return CRTC::TypeUM684R;
    if (type == CRTC::TypeMC6845) return CRTC::TypeMC6845;
    return CRTC::TypeUM6845;
}

void ApplicationSettings::set_crtc_type(CRTC::Type type)
{
    settings.setValue(QStringLiteral("emulation/crtc_type"), static_cast<int>(type));
}

MonitorSettings ApplicationSettings::monitor_settings() const
{
    MonitorSettings result;
    result.brightness = settings.value(QStringLiteral("monitor/brightness"),
                                       result.brightness).toFloat();
    result.contrast = settings.value(QStringLiteral("monitor/contrast"),
                                     result.contrast).toFloat();
    result.vertical_hold = settings.value(QStringLiteral("monitor/vertical_hold"),
                                          result.vertical_hold).toInt();
    result.scanline_intensity = settings.value(
        QStringLiteral("monitor/scanline_intensity"),
        result.scanline_intensity).toFloat();
    result.rgb_shift = settings.value(QStringLiteral("monitor/rgb_shift"),
                                      result.rgb_shift).toFloat();
    result.monitor_snow = settings.value(QStringLiteral("monitor/snow"),
                                         result.monitor_snow).toFloat();
    result.long_wave_distortion = settings.value(
        QStringLiteral("monitor/long_wave_distortion"),
        result.long_wave_distortion).toFloat();
    result.short_wave_distortion = settings.value(
        QStringLiteral("monitor/short_wave_distortion"),
        result.short_wave_distortion).toFloat();
    result.curvature = settings.value(QStringLiteral("monitor/curvature"),
                                      result.curvature).toFloat();
    result.border_rounding = settings.value(
        QStringLiteral("monitor/border_rounding"),
        result.border_rounding).toFloat();
    result.corner_smoothness = settings.value(
        QStringLiteral("monitor/corner_smoothness"),
        result.corner_smoothness).toFloat();
    result.phosphor_persistence = settings.value(
        QStringLiteral("monitor/phosphor_persistence"),
        result.phosphor_persistence).toBool();
    const auto read_aperture = [this](const QString& prefix, HorizontalAperture& aperture) {
        bool valid_width = false;
        bool valid_center = false;
        const int width = settings.value(prefix + QStringLiteral("/width"), aperture.width).toInt(&valid_width);
        const float center = settings.value(prefix + QStringLiteral("/center"), aperture.center).toFloat(&valid_center);
        if (valid_width) aperture.width = std::clamp(width, 1, CRTC::VideoWidth);
        if (valid_center && std::isfinite(center)) {
            aperture.center = std::clamp(center, 0.0f, static_cast<float>(CRTC::VideoWidth));
        }
    };
    read_aperture(QStringLiteral("monitor/aperture/gt"), result.aperture.gt);
    read_aperture(QStringLiteral("monitor/aperture/ctm"), result.aperture.ctm);
    result.aperture.full_width = settings.value(QStringLiteral("monitor/aperture/full_width"), false).toBool();
    result.aperture.gt_reference_aspect =
        settings.value(QStringLiteral("monitor/aperture/gt_reference_aspect"), false).toBool();
    bool valid_beam_fwhm = false;
    const float beam_fwhm = settings.value(QStringLiteral("monitor/gt_beam_fwhm")).toFloat(&valid_beam_fwhm);
    if (valid_beam_fwhm && std::isfinite(beam_fwhm)) {
        result.gt_beam_fwhm = std::clamp(beam_fwhm, GtBeamFwhmMin, GtBeamFwhmMax);
    }
    result.ctm_mask.raster_bypass = settings.value(QStringLiteral("monitor/ctm_mask/rasterBypass"),
                                                   result.ctm_mask.raster_bypass).toBool();
    for (const auto& parameter : CtmMaskParameters) {
        auto& value = result.ctm_mask.*parameter.value;
        bool valid = false;
        const double saved = settings.value(QStringLiteral("monitor/ctm_mask/") +
                                            QString::fromLatin1(parameter.key), value).toDouble(&valid);
        if (valid && std::isfinite(saved)) {
            value = static_cast<float>(std::clamp(saved, parameter.minimum, parameter.maximum));
        }
    }
    return result;
}

void ApplicationSettings::set_monitor_settings(
    const MonitorSettings& monitor_settings)
{
    settings.setValue(QStringLiteral("monitor/brightness"),
                      monitor_settings.brightness);
    settings.setValue(QStringLiteral("monitor/contrast"),
                      monitor_settings.contrast);
    settings.setValue(QStringLiteral("monitor/vertical_hold"),
                      monitor_settings.vertical_hold);
    settings.setValue(QStringLiteral("monitor/scanline_intensity"),
                      monitor_settings.scanline_intensity);
    settings.setValue(QStringLiteral("monitor/rgb_shift"),
                      monitor_settings.rgb_shift);
    settings.setValue(QStringLiteral("monitor/snow"),
                      monitor_settings.monitor_snow);
    settings.setValue(QStringLiteral("monitor/long_wave_distortion"),
                      monitor_settings.long_wave_distortion);
    settings.setValue(QStringLiteral("monitor/short_wave_distortion"),
                      monitor_settings.short_wave_distortion);
    settings.setValue(QStringLiteral("monitor/curvature"),
                      monitor_settings.curvature);
    settings.setValue(QStringLiteral("monitor/border_rounding"),
                      monitor_settings.border_rounding);
    settings.setValue(QStringLiteral("monitor/corner_smoothness"),
                      monitor_settings.corner_smoothness);
    settings.setValue(QStringLiteral("monitor/phosphor_persistence"),
                      monitor_settings.phosphor_persistence);
    settings.setValue(QStringLiteral("monitor/gt_beam_fwhm"), monitor_settings.gt_beam_fwhm);
    const auto write_aperture = [this](const QString& prefix, const HorizontalAperture& aperture) {
        settings.setValue(prefix + QStringLiteral("/width"), aperture.width);
        settings.setValue(prefix + QStringLiteral("/center"), aperture.center);
    };
    write_aperture(QStringLiteral("monitor/aperture/gt"), monitor_settings.aperture.gt);
    write_aperture(QStringLiteral("monitor/aperture/ctm"), monitor_settings.aperture.ctm);
    settings.setValue(QStringLiteral("monitor/aperture/full_width"), monitor_settings.aperture.full_width);
    settings.setValue(QStringLiteral("monitor/aperture/gt_reference_aspect"), monitor_settings.aperture.gt_reference_aspect);
    settings.setValue(QStringLiteral("monitor/ctm_mask/rasterBypass"), monitor_settings.ctm_mask.raster_bypass);
    for (const auto& parameter : CtmMaskParameters) {
        settings.setValue(QStringLiteral("monitor/ctm_mask/") + QString::fromLatin1(parameter.key),
                          monitor_settings.ctm_mask.*parameter.value);
    }
    settings.sync();
}

EmulationSpeedSettings ApplicationSettings::emulation_speed_settings() const
{
    EmulationSpeedSettings result;
    result.percent = std::clamp(
        settings.value(QStringLiteral("emulation/speed_percent"), 100).toInt(),
        25, 500);
    result.insane_mode = settings.value(
        QStringLiteral("emulation/insane_mode"), false).toBool();
    return result;
}

void ApplicationSettings::set_emulation_speed_settings(
    const EmulationSpeedSettings& speed_settings)
{
    settings.setValue(QStringLiteral("emulation/speed_percent"),
                      std::clamp(speed_settings.percent, 25, 500));
    settings.setValue(QStringLiteral("emulation/insane_mode"),
                      speed_settings.insane_mode);
    settings.sync();
}

DebuggerDisassemblySettings
ApplicationSettings::debugger_disassembly_settings() const
{
    DebuggerDisassemblySettings result;
    const QString platform = settings.value(
        QStringLiteral("debugger/disassembly_platform"),
        QStringLiteral("z80")).toString();
    result.platform = platform.compare(QStringLiteral("8080"),
                                       Qt::CaseInsensitive) == 0
        ? DebuggerDisassemblyPlatform::Intel8080
        : DebuggerDisassemblyPlatform::ZilogZ80;
    result.capital = settings.value(
        QStringLiteral("debugger/disassembly_capital"), false).toBool();
    result.use_db = settings.value(
        QStringLiteral("debugger/disassembly_use_db"), false).toBool();
    return result;
}

void ApplicationSettings::set_debugger_disassembly_settings(
    const DebuggerDisassemblySettings& debugger_settings)
{
    settings.setValue(
        QStringLiteral("debugger/disassembly_platform"),
        debugger_settings.platform == DebuggerDisassemblyPlatform::Intel8080
            ? QStringLiteral("8080") : QStringLiteral("z80"));
    settings.setValue(QStringLiteral("debugger/disassembly_capital"),
                      debugger_settings.capital);
    settings.setValue(QStringLiteral("debugger/disassembly_use_db"),
                      debugger_settings.use_db);
    settings.sync();
}

QString ApplicationSettings::breakpoint_directory() const
{
    return settings.value(
        QStringLiteral("debugger/breakpoint_last_directory")).toString();
}

void ApplicationSettings::set_breakpoint_directory(const QString& directory)
{
    if (!directory.isEmpty()) {
        settings.setValue(QStringLiteral("debugger/breakpoint_last_directory"),
                          directory);
        settings.sync();
    }
}

bool ApplicationSettings::resizable_window() const
{
    return settings.value(QStringLiteral("window/resizable"), true).toBool();
}

void ApplicationSettings::set_resizable_window(bool enabled)
{
    settings.setValue(QStringLiteral("window/resizable"), enabled);
    settings.sync();
}

bool ApplicationSettings::fullscreen() const
{
    return settings.value(QStringLiteral("window/fullscreen"), false).toBool();
}

void ApplicationSettings::set_fullscreen(bool enabled)
{
    settings.setValue(QStringLiteral("window/fullscreen"), enabled);
    settings.sync();
}

bool ApplicationSettings::fullscreen_fit_to_screen() const
{
    return settings.value(QStringLiteral("window/fullscreen_fit_to_screen"), false).toBool();
}

void ApplicationSettings::set_fullscreen_fit_to_screen(bool enabled)
{
    settings.setValue(QStringLiteral("window/fullscreen_fit_to_screen"), enabled);
    settings.sync();
}

bool ApplicationSettings::hide_menu_bar_in_fullscreen() const
{
    return settings.value(
        QStringLiteral("window/hide_menu_bar_in_fullscreen"), true).toBool();
}

void ApplicationSettings::set_hide_menu_bar_in_fullscreen(bool enabled)
{
    settings.setValue(QStringLiteral("window/hide_menu_bar_in_fullscreen"),
                      enabled);
    settings.sync();
}

bool ApplicationSettings::hide_status_bar_in_fullscreen() const
{
    return settings.value(
        QStringLiteral("window/hide_status_bar_in_fullscreen"), true).toBool();
}

void ApplicationSettings::set_hide_status_bar_in_fullscreen(bool enabled)
{
    settings.setValue(QStringLiteral("window/hide_status_bar_in_fullscreen"),
                      enabled);
    settings.sync();
}

bool ApplicationSettings::hide_mouse_pointer() const
{
    return settings.value(
        QStringLiteral("window/hide_mouse_pointer"), false).toBool();
}

void ApplicationSettings::set_hide_mouse_pointer(bool enabled)
{
    settings.setValue(QStringLiteral("window/hide_mouse_pointer"), enabled);
    settings.sync();
}

QString ApplicationSettings::binary_directory() const
{
    return settings.value(QStringLiteral("binary/directory")).toString();
}

void ApplicationSettings::set_binary_directory(const QString& directory)
{
    settings.setValue(QStringLiteral("binary/directory"), directory);
    settings.sync();
}

unsigned int ApplicationSettings::binary_load_address() const
{
    return settings.value(QStringLiteral("binary/load_address"), 0xc000u)
        .toUInt() & 0xffffu;
}

void ApplicationSettings::set_binary_load_address(unsigned int address)
{
    settings.setValue(QStringLiteral("binary/load_address"), address & 0xffffu);
    settings.sync();
}

QString ApplicationSettings::filename() const
{
    return settings.fileName();
}
