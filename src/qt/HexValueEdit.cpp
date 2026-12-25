#include "HexValueEdit.hpp"

#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QStyleOptionFrame>
#include <QValidator>

#include <algorithm>

HexValueEdit::HexValueEdit(int digits, QWidget *parent)
    : HexValueEdit(digits, Access::ReadOnly, parent)
{
}

HexValueEdit::HexValueEdit(int digits, Access access, QWidget *parent)
    : QLineEdit(parent)
    , digits(digits)
{
    const bool read_only = access == Access::ReadOnly;
    setReadOnly(read_only);
    setFocusPolicy(read_only ? Qt::NoFocus : Qt::StrongFocus);
    setAlignment(Qt::AlignCenter);
    setMaxLength(digits);
    setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-9A-Fa-f]{%1}").arg(digits)), this));
    setText(QString(digits, QLatin1Char('0')));
    setCursorPosition(0);
    setFixedWidth(fontMetrics().horizontalAdvance(QString(digits, QLatin1Char('0'))) + 12);

    // A normal QLineEdit has insertion semantics.  Editable HexValueEdit fields
    // deliberately do not: every key overwrites exactly one fixed digit.  The
    // context menu would re-introduce cut/delete operations that can change the
    // string length, so keep the control keyboard/mouse based.
    if (!read_only) setContextMenuPolicy(Qt::NoContextMenu);

    connect(this, &QLineEdit::cursorPositionChanged, this,
            [this](int, int) { update(); });
    connect(this, &QLineEdit::textChanged, this,
            [this] { update(); });
}

void HexValueEdit::set_hex_value(unsigned int value)
{
    const int position = cursorPosition();
    setText(QStringLiteral("%1").arg(value, digits, 16, QLatin1Char('0')).toUpper());
    move_block_cursor(position);
}

unsigned int HexValueEdit::hex_value(bool *valid) const
{
    bool conversion_valid = false;
    const unsigned int value = text().toUInt(&conversion_valid, 16);
    conversion_valid = conversion_valid && hasAcceptableInput();
    if (valid) *valid = conversion_valid;
    return conversion_valid ? value : 0;
}

void HexValueEdit::set_binary_value(unsigned int value)
{
    QString result;
    result.reserve(digits);
    for (int bit = digits - 1; bit >= 0; --bit) {
        result += (value & (1u << bit)) ? QLatin1Char('1') : QLatin1Char('0');
    }
    const int position = cursorPosition();
    setText(result);
    move_block_cursor(position);
}

void HexValueEdit::set_binary_mode()
{
    binary_mode = true;
    setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[01]{%1}").arg(digits)), this));
}

unsigned int HexValueEdit::edited_value() const
{
    bool valid = false;
    const unsigned int value = text().toUInt(&valid, binary_mode ? 2 : 16);
    return valid ? value : 0;
}

void HexValueEdit::set_alert(bool alert)
{
    QPalette colours = palette();
    colours.setColor(QPalette::Base, alert ? QColor(255, 190, 190) : QColor(Qt::white));
    setPalette(colours);
}

void HexValueEdit::set_highlighted(bool highlighted)
{
    QPalette colours = palette();
    colours.setColor(QPalette::Base,
                     highlighted ? QColor(255, 250, 205) : QColor(Qt::white));
    setPalette(colours);
}

bool HexValueEdit::try_replace_digit(int position, QChar digit)
{
    if (isReadOnly() || position < 0 || position >= digits) return false;

    QString candidate = text();
    if (candidate.size() != digits) candidate = candidate.leftJustified(
        digits, QLatin1Char('0'), true);
    candidate[position] = digit.toUpper();

    if (const QValidator *input_validator = validator()) {
        QString validated = candidate;
        int validator_position = position;
        if (input_validator->validate(validated, validator_position) != QValidator::Acceptable)
            return false;
    }

    if (candidate == text()) return true;

    setText(candidate);
    emit textEdited(candidate);
    emit valueEdited(edited_value());
    return true;
}

void HexValueEdit::move_block_cursor(int position)
{
    if (digits <= 0) return;
    setCursorPosition(std::clamp(position, 0, digits - 1));
    deselect();
    update();
}

void HexValueEdit::paste_hex_value()
{
    QString pasted = QApplication::clipboard()->text().trimmed().toUpper();
    if (pasted.startsWith(QStringLiteral("0X"))) pasted.remove(0, 2);
    pasted.remove(QLatin1Char(' '));

    if (pasted.size() != digits) return;

    QString candidate = pasted;
    if (const QValidator *input_validator = validator()) {
        int position = 0;
        if (input_validator->validate(candidate, position) != QValidator::Acceptable) return;
    }

    setText(candidate);
    emit textEdited(candidate);
    emit valueEdited(edited_value());
    move_block_cursor(digits - 1);
}

void HexValueEdit::keyPressEvent(QKeyEvent *event)
{
    if (isReadOnly()) {
        QLineEdit::keyPressEvent(event);
        return;
    }

    const bool control = event->modifiers().testFlag(Qt::ControlModifier);
    if (control && event->key() == Qt::Key_C) {
        QApplication::clipboard()->setText(text());
        return;
    }
    if (control && event->key() == Qt::Key_V) {
        paste_hex_value();
        return;
    }
    if (control && event->key() == Qt::Key_A) {
        move_block_cursor(0);
        return;
    }

    switch (event->key()) {
    case Qt::Key_Left:
        move_block_cursor(cursorPosition() - 1);
        return;
    case Qt::Key_Right:
        move_block_cursor(cursorPosition() + 1);
        return;
    case Qt::Key_Home:
        move_block_cursor(0);
        return;
    case Qt::Key_End:
        move_block_cursor(digits - 1);
        return;
    case Qt::Key_Backspace: {
        const int position = cursorPosition() > 0 ? cursorPosition() - 1 : 0;
        if (try_replace_digit(position, QLatin1Char('0'))) move_block_cursor(position);
        return;
    }
    case Qt::Key_Delete:
        try_replace_digit(cursorPosition(), QLatin1Char('0'));
        move_block_cursor(cursorPosition());
        return;
    default:
        break;
    }

    const QString input = event->text().toUpper();
    if (input.size() == 1) {
        const QChar digit = input.front();
        const bool hexadecimal =
            (digit >= QLatin1Char('0') && digit <= QLatin1Char('9')) ||
            (digit >= QLatin1Char('A') && digit <= QLatin1Char('F'));
        if (hexadecimal) {
            const int position = cursorPosition();
            if (try_replace_digit(position, digit))
                move_block_cursor(position + 1);
            return;
        }
    }

    // Keep QLineEdit's standard handling for Return/Enter (returnPressed and
    // editingFinished), Escape, Tab focus traversal and other non-text keys.
    QLineEdit::keyPressEvent(event);
}

void HexValueEdit::mousePressEvent(QMouseEvent *event)
{
    if (isReadOnly()) {
        QLineEdit::mousePressEvent(event);
        return;
    }

    setFocus(Qt::MouseFocusReason);
    move_block_cursor(cursorPositionAt(event->position().toPoint()));
    event->accept();
}

void HexValueEdit::focusInEvent(QFocusEvent *event)
{
    QLineEdit::focusInEvent(event);
    move_block_cursor(0);
}

void HexValueEdit::focusOutEvent(QFocusEvent *event)
{
    QLineEdit::focusOutEvent(event);
    update();
}

void HexValueEdit::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QStyleOptionFrame option;
    initStyleOption(&option);

    QPainter painter(this);
    painter.setClipRect(rect());
    style()->drawPrimitive(QStyle::PE_PanelLineEdit, &option, &painter, this);

    QRect contents = style()->subElementRect(QStyle::SE_LineEditContents, &option, this);
    const QMargins margins = textMargins();
    contents.adjust(margins.left(), margins.top(), -margins.right(), -margins.bottom());

    const QString value = text();
    const QFontMetrics metrics(font());
    const int text_width = metrics.horizontalAdvance(value);

    int text_x = contents.left();
    const Qt::Alignment horizontal = alignment() & Qt::AlignHorizontal_Mask;
    if (horizontal == Qt::AlignHCenter)
        text_x += (contents.width() - text_width) / 2;
    else if (horizontal == Qt::AlignRight)
        text_x += contents.width() - text_width;

    const int text_y = contents.top() + (contents.height() - metrics.height()) / 2;
    const int baseline = text_y + metrics.ascent();

    const QPalette::ColorGroup group = isEnabled() ? QPalette::Active : QPalette::Disabled;
    painter.setPen(palette().color(group, QPalette::Text));
    painter.drawText(text_x, baseline, value);

    if (!isReadOnly() && hasFocus() && !value.isEmpty()) {
        const int position = std::clamp(cursorPosition(), 0, digits - 1);
        const int prefix_width = metrics.horizontalAdvance(value.left(position));
        const int next_width = metrics.horizontalAdvance(value.left(position + 1));
        const int cell_width = std::max(1, next_width - prefix_width);
        const QRect block(text_x + prefix_width, text_y, cell_width, metrics.height());

        painter.fillRect(block, palette().color(group, QPalette::Highlight));
        painter.setPen(palette().color(group, QPalette::HighlightedText));
        painter.drawText(block.left(), baseline, value.mid(position, 1));
    }
}
