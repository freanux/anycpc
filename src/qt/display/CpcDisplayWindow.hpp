#ifndef CPCDISPLAYWINDOW_HPP
#define CPCDISPLAYWINDOW_HPP

#include <QWindow>

#include "CpcInputQueue.hpp"

class CpcDisplayWindow final : public QWindow
{
    Q_OBJECT

signals:
    void surface_exposed();
    void surface_resized();
    void render_requested();
    void key_event_enqueued();

public:
    explicit CpcDisplayWindow(CpcInputQueue& input_queue,
                              QWindow* parent = nullptr);

    static bool is_keyboard_layer_key(const QKeyEvent *event);
    void enqueue_key_event(QKeyEvent *event, bool pressed);

protected:
    bool event(QEvent *event) override;
    void exposeEvent(QExposeEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    CpcInputQueue& input_queue;
};

#endif // CPCDISPLAYWINDOW_HPP
