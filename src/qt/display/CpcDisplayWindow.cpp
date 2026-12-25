#include "CpcDisplayWindow.hpp"

#include <QEvent>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QSurfaceFormat>

#include <linux/input-event-codes.h>

namespace {

constexpr std::uint32_t XkbOffset = 8;

}

bool CpcDisplayWindow::is_keyboard_layer_key(const QKeyEvent *event)
{
    const std::uint32_t native_scan_code = event->nativeScanCode();
    return event->key() == Qt::Key_NumLock ||
           native_scan_code == static_cast<std::uint32_t>(KEY_NUMLOCK) ||
           native_scan_code ==
               static_cast<std::uint32_t>(KEY_NUMLOCK) + XkbOffset;
}

CpcDisplayWindow::CpcDisplayWindow(CpcInputQueue& input_queue, QWindow* parent)
    : QWindow(parent), input_queue(input_queue)
{
    setSurfaceType(QSurface::OpenGLSurface);

    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    // All bundled shaders use GLSL 3.30, so the requested context must be at
    // least OpenGL 3.3. GLX commonly returned a newer context for the former
    // 3.1 request, while EGL/Wayland may honor it exactly.
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setSwapBehavior(QSurfaceFormat::DoubleBuffer);
    // Keep the window-surface swap synchronized. In particular, Wayland/EGL
    // drives presentation through compositor frame callbacks; an immediate
    // swap interval is neither needed for the independently timed CPC core nor
    // a portable way to present a native child window.
    format.setSwapInterval(1);

    setFormat(format);
}

bool CpcDisplayWindow::event(QEvent *event) {
    if (event->type() == QEvent::UpdateRequest) {
        emit render_requested();
        return true;
    }
    return QWindow::event(event);
}

void CpcDisplayWindow::exposeEvent(QExposeEvent*) {
    if (isExposed()) {
        emit surface_exposed();
    }
}

void CpcDisplayWindow::resizeEvent(QResizeEvent *event) {
    Q_UNUSED(event);
    emit surface_resized();
}

void CpcDisplayWindow::enqueue_key_event(QKeyEvent* event, bool pressed) {
    if (event->isAutoRepeat()) {
        return;
    }

    const std::uint32_t scan_code = event->nativeScanCode();
    const bool keyboard_layer_toggle = is_keyboard_layer_key(event);
    if (scan_code == 0 && !keyboard_layer_toggle) {
        return;
    }

    input_queue.push({
        scan_code,
        pressed,
        keyboard_layer_toggle
    });
    emit key_event_enqueued();
}
