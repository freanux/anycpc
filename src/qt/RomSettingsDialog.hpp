#ifndef ROMSETTINGSDIALOG_HPP
#define ROMSETTINGSDIALOG_HPP

#include "RomSource.hpp"

#include <QDialog>

#include <array>

class QComboBox;
class QGridLayout;

class RomSettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    static constexpr int RomCount = 17;
    using RomSources = std::array<RomSource, RomCount>;

    explicit RomSettingsDialog(const RomSources& sources,
                               const QString& initial_directory,
                               QWidget *parent = nullptr);

    RomSources rom_sources() const;
    QString last_directory() const;

private:
    std::array<QComboBox *, RomCount> rom_boxes{};
    QString directory;

    void add_rom_row(QGridLayout *layout, int row, int column,
                     int source_index, const QString& label);
    void select_source(QComboBox *box, const RomSource& source);
    void browse_rom(int source_index);
};

#endif // ROMSETTINGSDIALOG_HPP
