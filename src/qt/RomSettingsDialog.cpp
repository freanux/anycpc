#include "RomSettingsDialog.hpp"
#include "Resources.hpp"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

constexpr int SourceTypeRole = Qt::UserRole;
constexpr int SourceNameRole = Qt::UserRole + 1;

}

RomSettingsDialog::RomSettingsDialog(const RomSources& sources,
                                     const QString& initial_directory,
                                     QWidget *parent)
    : QDialog(parent), directory(initial_directory)
{
    setWindowTitle(tr("ROMs"));
    setModal(true);

    auto *main_layout = new QVBoxLayout(this);
    auto *group = new QGroupBox(tr("ROMs/Expansion"), this);
    auto *grid = new QGridLayout(group);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(4, 1);

    add_rom_row(grid, 0, 0, 0, tr("Lower"));
    for (int rom = 0; rom < 8; ++rom) {
        const QString number = QString::number(rom, 16)
            .rightJustified(2, QLatin1Char('0')).toUpper();
        add_rom_row(grid, rom + 1, 0, rom + 1,
                    tr("Upper %1").arg(number));
    }
    for (int rom = 8; rom < 16; ++rom) {
        const QString number = QString::number(rom, 16)
            .rightJustified(2, QLatin1Char('0')).toUpper();
        add_rom_row(grid, rom - 7, 3, rom + 1,
                    tr("Upper %1").arg(number));
    }

    for (int index = 0; index < RomCount; ++index) {
        select_source(rom_boxes[index], sources[index]);
    }

    main_layout->addWidget(group);

    auto *button_layout = new QHBoxLayout;
    auto *ok_button = new QPushButton(tr("&Ok"), this);
    auto *cancel_button = new QPushButton(tr("&Cancel"), this);
    ok_button->setDefault(true);
    connect(ok_button, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_button, &QPushButton::clicked, this, &QDialog::reject);
    button_layout->addWidget(ok_button);
    button_layout->addStretch();
    button_layout->addWidget(cancel_button);
    main_layout->addLayout(button_layout);

    rom_boxes[0]->setFocus();
}

void RomSettingsDialog::add_rom_row(QGridLayout *layout, int row, int column,
                                    int source_index, const QString& label)
{
    auto *box = new QComboBox(this);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(18);
    box->addItem(tr("[empty]"), static_cast<int>(RomSourceType::Empty));
    box->setItemData(0, QString(), SourceNameRole);

    for (const auto& resource : Resources::built_in_roms()) {
        const QString resource_name = QString::fromStdString(resource);
        box->addItem(QFileInfo(resource_name).fileName().toUpper(),
                     static_cast<int>(RomSourceType::BuiltIn));
        box->setItemData(box->count() - 1, resource_name, SourceNameRole);
    }

    auto *browse = new QPushButton(QStringLiteral("..."), this);
    browse->setFixedWidth(browse->sizeHint().height());
    browse->setFocusPolicy(Qt::NoFocus);
    connect(browse, &QPushButton::clicked, this,
            [this, source_index] { browse_rom(source_index); });

    layout->addWidget(new QLabel(label, this), row, column);
    layout->addWidget(box, row, column + 1);
    layout->addWidget(browse, row, column + 2);
    rom_boxes[source_index] = box;
}

void RomSettingsDialog::select_source(QComboBox *box, const RomSource& source)
{
    for (int index = 0; index < box->count(); ++index) {
        if (box->itemData(index, SourceTypeRole).toInt() ==
                static_cast<int>(source.type) &&
            box->itemData(index, SourceNameRole).toString().toUtf8().toStdString() ==
                source.name) {
            box->setCurrentIndex(index);
            return;
        }
    }

    if (source.type == RomSourceType::File && !source.name.empty()) {
        const QString filename = QString::fromUtf8(source.name.c_str());
        box->addItem(QFileInfo(filename).fileName().toUpper(),
                     static_cast<int>(RomSourceType::File));
        box->setItemData(box->count() - 1, filename, SourceNameRole);
        box->setCurrentIndex(box->count() - 1);
    } else {
        box->setCurrentIndex(0);
    }
}

void RomSettingsDialog::browse_rom(int source_index)
{
    QComboBox *box = rom_boxes[source_index];
    QString selected_file;
    if (box->currentData(SourceTypeRole).toInt() ==
        static_cast<int>(RomSourceType::File)) {
        selected_file = box->currentData(SourceNameRole).toString();
    }

    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Load ROM"), selected_file.isEmpty() ? directory : selected_file,
        tr("CPC ROM images (*.rom *.ROM);;All files (*)"));
    if (filename.isEmpty()) return;

    directory = QFileInfo(filename).absolutePath();
    const RomSource source{RomSourceType::File,
                           filename.toUtf8().toStdString()};
    select_source(box, source);
}

RomSettingsDialog::RomSources RomSettingsDialog::rom_sources() const
{
    RomSources result;
    for (int index = 0; index < RomCount; ++index) {
        const QComboBox *box = rom_boxes[index];
        result[index].type = static_cast<RomSourceType>(
            box->currentData(SourceTypeRole).toInt());
        result[index].name =
            box->currentData(SourceNameRole).toString().toUtf8().toStdString();
    }
    return result;
}

QString RomSettingsDialog::last_directory() const
{
    return directory;
}
