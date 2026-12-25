#include "ByteDumpView.hpp"

#include <algorithm>
#include <QAbstractItemModel>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QStyle>

ByteDumpView::ByteDumpView(int bytes_column, int data_column,
                           int edit_text_vertical_offset, QWidget *parent)
    : QTableView(parent)
    , bytes_column(bytes_column)
    , data_column(data_column)
    , edit_text_vertical_offset(edit_text_vertical_offset)
    , editing_enabled(false)
    , byte_selected(false)
    , selected_address(0)
    , maximum_address(0)
    , edit_mode(EditMode::Hexadecimal)
    , hex_nibble(0)
{
    setFocusPolicy(Qt::NoFocus);
}

void ByteDumpView::setModel(QAbstractItemModel *new_model)
{
    if (model_reset_connection) {
        disconnect(model_reset_connection);
    }
    QTableView::setModel(new_model);
    clearSelection();
    setCurrentIndex(QModelIndex());
    if (new_model) {
        model_reset_connection = connect(
            new_model, &QAbstractItemModel::modelReset, this, [this] {
                pending_values.clear();
                clearSelection();
                setCurrentIndex(QModelIndex());
                viewport()->update();
            });
    }
}

void ByteDumpView::set_byte_editing_enabled(
    bool enabled, unsigned int new_maximum_address)
{
    editing_enabled = enabled;
    maximum_address = new_maximum_address;
    if (editing_enabled && byte_selected &&
        selected_address > maximum_address) {
        selected_address = maximum_address;
    }
    setFocusPolicy(editing_enabled ? Qt::ClickFocus : Qt::NoFocus);
    if (!editing_enabled && hasFocus()) {
        clearFocus();
    }
    clearSelection();
    setCurrentIndex(QModelIndex());
    viewport()->update();
}

QRect ByteDumpView::byte_rect(
    int row, int byte_index, EditMode mode) const
{
    if (!model() || row < 0 || byte_index < 0) return QRect();

    const int column = mode == EditMode::Hexadecimal
        ? bytes_column : data_column;
    const QRect cell = visualRect(model()->index(row, column));
    if (!cell.isValid()) return QRect();

    const int character_width = fontMetrics().horizontalAdvance(
        QLatin1Char('0'));
    if (mode == EditMode::Hexadecimal) {
        const int text_width = character_width * 47;
        const int text_left = cell.left() + (cell.width() - text_width) / 2;
        return QRect(text_left + byte_index * character_width * 3,
                     cell.top(), character_width * 2, cell.height());
    }

    const int text_width = character_width * 17;
    const int text_margin = style()->pixelMetric(
        QStyle::PM_FocusFrameHMargin, nullptr, this) + 1;
    const int text_left = cell.right() + 1 - text_margin - text_width;
    return QRect(text_left + byte_index * character_width,
                 cell.top(), character_width, cell.height());
}

void ByteDumpView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QTableView::mousePressEvent(event);
        clearSelection();
        setCurrentIndex(QModelIndex());
        return;
    }

    if (!editing_enabled) {
        clearSelection();
        setCurrentIndex(QModelIndex());
        event->accept();
        return;
    }

    const QModelIndex index = indexAt(event->position().toPoint());
    if (!index.isValid() ||
        (index.column() != bytes_column && index.column() != data_column)) {
        clearSelection();
        setCurrentIndex(QModelIndex());
        event->accept();
        return;
    }

    const EditMode mode = index.column() == bytes_column
        ? EditMode::Hexadecimal : EditMode::Character;
    const int count = byte_count_at_row(index.row());
    for (int byte_index = 0; byte_index < count; ++byte_index) {
        QRect hit_rect = byte_rect(index.row(), byte_index, mode);
        if (mode == EditMode::Hexadecimal && byte_index + 1 < count) {
            hit_rect.setRight(hit_rect.right() + fontMetrics().horizontalAdvance(
                QLatin1Char('0')));
        }
        if (!hit_rect.contains(event->position().toPoint())) continue;

        int nibble = 0;
        if (mode == EditMode::Hexadecimal) {
            const QRect value_rect = byte_rect(index.row(), byte_index, mode);
            nibble = event->position().x() >= value_rect.center().x() ? 1 : 0;
        }
        clearSelection();
        setCurrentIndex(QModelIndex());
        select_byte(byte_address_at(index.row(), byte_index), mode, nibble);
        setFocus(Qt::MouseFocusReason);
        event->accept();
        return;
    }

    clearSelection();
    setCurrentIndex(QModelIndex());
    event->accept();
}

void ByteDumpView::mouseDoubleClickEvent(QMouseEvent *event)
{
    mousePressEvent(event);
}

bool ByteDumpView::current_byte(byte& value) const
{
    int row = 0;
    int byte_index = 0;
    if (!byte_selected ||
        !locate_byte(selected_address, row, byte_index, value)) {
        return false;
    }
    const auto pending = pending_values.find(selected_address);
    if (pending != pending_values.end()) {
        value = pending->second;
    }
    return true;
}

void ByteDumpView::select_byte(
    unsigned int address, EditMode mode, int nibble)
{
    byte_selected = true;
    selected_address = std::min(address, maximum_address);
    edit_mode = mode;
    hex_nibble = std::clamp(nibble, 0, 1);

    int row = 0;
    int byte_index = 0;
    byte value = 0;
    if (!locate_byte(selected_address, row, byte_index, value)) {
        emit reveal_edit_address_requested(selected_address);
    }
    viewport()->update();
}

void ByteDumpView::move_byte(long long address, int nibble)
{
    const unsigned int target = static_cast<unsigned int>(std::clamp<long long>(
        address, 0, static_cast<long long>(maximum_address)));
    select_byte(target, edit_mode, nibble < 0 ? hex_nibble : nibble);
}

void ByteDumpView::replace_byte(byte value)
{
    pending_values[selected_address] = value;
    emit byte_edited(selected_address, value);
    viewport()->update();
}

void ByteDumpView::keyPressEvent(QKeyEvent *event)
{
    if (!editing_enabled || !byte_selected) {
        QTableView::keyPressEvent(event);
        clearSelection();
        setCurrentIndex(QModelIndex());
        return;
    }

    const bool control = event->modifiers().testFlag(Qt::ControlModifier);
    const long long address = selected_address;
    switch (event->key()) {
        case Qt::Key_Left:
            if (edit_mode == EditMode::Hexadecimal && hex_nibble == 1) {
                hex_nibble = 0;
                viewport()->update();
            } else {
                move_byte(address - 1,
                          edit_mode == EditMode::Hexadecimal ? 1 : 0);
            }
            return;
        case Qt::Key_Right:
            if (edit_mode == EditMode::Hexadecimal && hex_nibble == 0) {
                hex_nibble = 1;
                viewport()->update();
            } else {
                move_byte(address + 1, 0);
            }
            return;
        case Qt::Key_Up:
            move_byte(address - 16);
            return;
        case Qt::Key_Down:
            move_byte(address + 16);
            return;
        case Qt::Key_Home:
            move_byte(control ? 0 : address - address % 16, 0);
            return;
        case Qt::Key_End:
            move_byte(control ? maximum_address
                              : std::min<long long>(address - address % 16 + 15,
                                                    maximum_address),
                      edit_mode == EditMode::Hexadecimal ? 1 : 0);
            return;
        case Qt::Key_PageUp:
            move_byte(address - std::max(1, model()->rowCount()) * 16LL);
            return;
        case Qt::Key_PageDown:
            move_byte(address + std::max(1, model()->rowCount()) * 16LL);
            return;
        case Qt::Key_Delete:
            replace_byte(0);
            return;
        case Qt::Key_Backspace:
            move_byte(address - 1, 0);
            replace_byte(0);
            return;
        case Qt::Key_Escape:
            byte_selected = false;
            clearFocus();
            viewport()->update();
            return;
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
            QWidget::focusNextPrevChild(
                event->key() == Qt::Key_Tab &&
                !event->modifiers().testFlag(Qt::ShiftModifier));
            return;
        default:
            break;
    }

    if (control || event->text().size() != 1) {
        QTableView::keyPressEvent(event);
        clearSelection();
        setCurrentIndex(QModelIndex());
        return;
    }

    byte old_value = 0;
    if (!current_byte(old_value)) return;

    const QChar input = event->text().front();
    if (edit_mode == EditMode::Hexadecimal) {
        int digit = -1;
        if (input >= QLatin1Char('0') && input <= QLatin1Char('9')) {
            digit = input.unicode() - QLatin1Char('0').unicode();
        } else {
            const QChar upper = input.toUpper();
            if (upper >= QLatin1Char('A') && upper <= QLatin1Char('F')) {
                digit = upper.unicode() - QLatin1Char('A').unicode() + 10;
            }
        }
        if (digit < 0) return;

        const byte value = hex_nibble == 0
            ? static_cast<byte>((old_value & 0x0f) | (digit << 4))
            : static_cast<byte>((old_value & 0xf0) | digit);
        replace_byte(value);
        if (hex_nibble == 0) {
            hex_nibble = 1;
            viewport()->update();
        } else {
            move_byte(address + 1, 0);
        }
        return;
    }

    const ushort character = input.unicode();
    if (character >= 32 && character <= 126) {
        replace_byte(static_cast<byte>(character));
        move_byte(address + 1, 0);
    }
}

void ByteDumpView::draw_byte(
    QPainter& painter, const QRect& rect, const QString& text,
    const QColor& background, const QColor& foreground) const
{
    painter.fillRect(rect.adjusted(0, 1, 0, -1), background);
    painter.setPen(foreground);
    painter.drawText(rect.translated(0, edit_text_vertical_offset),
                     Qt::AlignCenter, text);
}

void ByteDumpView::paintEvent(QPaintEvent *event)
{
    QTableView::paintEvent(event);
    if (!editing_enabled || !byte_selected) return;

    int row = 0;
    int byte_index = 0;
    byte value = 0;
    if (!locate_byte(selected_address, row, byte_index, value)) return;
    const auto pending = pending_values.find(selected_address);
    if (pending != pending_values.end()) value = pending->second;

    const QString hex = QStringLiteral("%1")
        .arg(value, 2, 16, QLatin1Char('0')).toUpper();
    const QString character(value >= 32 && value <= 126
        ? QChar::fromLatin1(static_cast<char>(value)) : QLatin1Char('.'));
    const QColor mirror_background(255, 250, 205);
    const QColor mirror_foreground(180, 0, 0);

    QPainter painter(viewport());
    painter.setFont(font());
    const QRect hex_rect = byte_rect(row, byte_index, EditMode::Hexadecimal);
    const QRect character_rect = byte_rect(row, byte_index, EditMode::Character);

    if (edit_mode == EditMode::Hexadecimal) {
        draw_byte(painter, character_rect, character,
                  mirror_background, mirror_foreground);
        draw_byte(painter, hex_rect, hex, mirror_background,
                  palette().color(QPalette::Text));
        if (hasFocus()) {
            const int character_width = fontMetrics().horizontalAdvance(
                QLatin1Char('0'));
            QRect cursor_rect = hex_rect;
            cursor_rect.setLeft(hex_rect.left() + hex_nibble * character_width);
            cursor_rect.setWidth(character_width);
            draw_byte(painter, cursor_rect, hex.mid(hex_nibble, 1),
                      palette().color(QPalette::Highlight),
                      palette().color(QPalette::HighlightedText));
        }
    } else {
        draw_byte(painter, hex_rect, hex,
                  mirror_background, mirror_foreground);
        draw_byte(painter, character_rect, character,
                  hasFocus() ? palette().color(QPalette::Highlight)
                             : mirror_background,
                  hasFocus() ? palette().color(QPalette::HighlightedText)
                             : palette().color(QPalette::Text));
    }
}

void ByteDumpView::focusInEvent(QFocusEvent *event)
{
    QTableView::focusInEvent(event);
    clearSelection();
    setCurrentIndex(QModelIndex());
    viewport()->update();
}

void ByteDumpView::focusOutEvent(QFocusEvent *event)
{
    QTableView::focusOutEvent(event);
    viewport()->update();
}
