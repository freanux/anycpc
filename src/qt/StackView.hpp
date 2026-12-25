#ifndef STACKVIEW_HPP
#define STACKVIEW_HPP

#include <QTableView>

class QResizeEvent;
class QShowEvent;
class QWheelEvent;

class StackView final : public QTableView
{
    Q_OBJECT

public:
    explicit StackView(QWidget *parent = nullptr);
    void setModel(QAbstractItemModel *model) override;

signals:
    void scroll_lines_requested(int lines);
    void visible_line_count_changed(int line_count);

protected:
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    int last_visible_line_count;

    void update_visible_line_count();
};

#endif // STACKVIEW_HPP
