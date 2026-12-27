#include "CpcDisplayRenderer.hpp"

#include "CRTC.hpp"
#include "CpcDisplayWindow.hpp"
#include "MemoryReader.hpp"
#include "Resources.hpp"
#include "Texture.hpp"
#include "VBO.hpp"

#include <QApplication>
#include <QImage>
#include <QDebug>
#include <QOpenGLContext>
#include <QPlatformSurfaceEvent>

#include <SDL2/SDL_opengl.h>

#include <exception>
#include <stdexcept>

namespace {

constexpr std::array<std::array<float, 3>, 3> GtPhosphorColours{{
    {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.75f, 0.0f}
}};

bool select_default_color_buffer(GLuint framebuffer_object)
{
    GLint draw_buffer = GL_NONE;
    glGetIntegerv(GL_DRAW_BUFFER0, &draw_buffer);
    if (draw_buffer != GL_NONE) return true;

    // Some EGL window surfaces start with GL_NONE selected even though their
    // default framebuffer is complete. Explicitly select the window color
    // buffer instead of allowing otherwise successful draws to be discarded.
    const GLenum primary_buffer = static_cast<GLenum>(
        framebuffer_object == 0 ? GL_BACK : GL_COLOR_ATTACHMENT0);
    const GLenum fallback_buffer = static_cast<GLenum>(
        framebuffer_object == 0 ? GL_FRONT : GL_NONE);
    const GLenum candidates[] = {primary_buffer, fallback_buffer};
    for (const GLenum candidate : candidates) {
        if (candidate == GL_NONE) continue;
        while (glGetError() != GL_NO_ERROR) {}
        glDrawBuffer(candidate);
        const GLenum draw_error = glGetError();
        if (draw_error != GL_NO_ERROR) continue;

        glGetIntegerv(GL_DRAW_BUFFER0, &draw_buffer);
        if (draw_buffer == GL_NONE) continue;

        glReadBuffer(candidate);
        const GLenum read_error = glGetError();
        if (read_error != GL_NO_ERROR) {
            qWarning() << "Could not select the default framebuffer read buffer";
        }
        return true;
    }

    qWarning() << "No color buffer is available for the default framebuffer";
    return false;
}

}

CpcDisplayRenderer::CpcDisplayRenderer(
    CpcDisplayWindow& window, CpcFrameExchange& frame_exchange, QObject *parent)
    : QObject(parent), window(window), frame_exchange(frame_exchange)
{
    window.installEventFilter(this);
    presentation_timer.setSingleShot(true);
    presentation_timer.setTimerType(Qt::PreciseTimer);
    presentation_timer.setInterval(16);
    connect(&presentation_timer, &QTimer::timeout,
            this, &CpcDisplayRenderer::present_scheduled_frame);
}

CpcDisplayRenderer::~CpcDisplayRenderer()
{
    shutdown();
}

bool CpcDisplayRenderer::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == &window && event->type() == QEvent::PlatformSurface &&
        static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() ==
            QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed) {
        shutdown();
    }
    return QObject::eventFilter(watched, event);
}

bool CpcDisplayRenderer::initialize()
{
    if (initialized) return true;
    if (!window.isExposed()) return false;

    context = new QOpenGLContext(this);
    context->setFormat(window.requestedFormat());
    if (!context->create()) {
        report_error("OpenGL initialization failed",
                     "Could not create the OpenGL context.");
        delete context;
        context = nullptr;
        return false;
    }
    if (!context->makeCurrent(&window)) {
        report_error("OpenGL initialization failed",
                     "Could not make the OpenGL context current.");
        delete context;
        context = nullptr;
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, context->defaultFramebufferObject());

    try {
        create_gl_objects();
        initialized = true;
    } catch (const std::exception& e) {
        report_error("OpenGL initialization failed", e.what());
        delete_gl_objects();
    } catch (...) {
        report_error("OpenGL initialization failed", "Unknown error.");
        delete_gl_objects();
    }
    context->doneCurrent();

    if (!initialized) {
        delete context;
        context = nullptr;
    }
    return initialized;
}

void CpcDisplayRenderer::shutdown()
{
    if (!context) return;
    if (initialized && context->makeCurrent(&window)) {
        delete_gl_objects();
        context->doneCurrent();
    } else if (initialized) {
        // The native surface may already be gone. Let context destruction
        // release its resources rather than invoking GL destructors without a
        // current context.
        abandon_gl_objects();
    }
    initialized = false;
    delete context;
    context = nullptr;
}

void CpcDisplayRenderer::present_latest_frame()
{
    presentation_timer.stop();
    if (initialized && !context->isValid()) shutdown();
    if (!initialized && !initialize()) return;

    CpcFrameExchange::AcquiredFrame acquired = frame_exchange.acquire_latest();
    if (!acquired.frame) return;

    if (render(acquired)) {
        for (const std::string& filename : acquired.display_screenshots) {
            save_display_screenshot(filename);
        }
        context->swapBuffers(&window);
        context->doneCurrent();
    }

    frame_exchange.release(acquired);
}

void CpcDisplayRenderer::schedule_frame()
{
    if (unthrottled) {
        // Keep the notification pending until presentation. The producer can
        // replace the pending frame without posting more GUI events.
        if (!presentation_timer.isActive()) presentation_timer.start();
        return;
    }

    if (!window.isExposed()) {
        // A QWindow update request may be discarded while a Wayland surface is
        // hidden. Rearm the producer notification so a later frame can retry
        // as soon as the surface becomes exposed again.
        frame_exchange.rearm_notification();
        return;
    }

    // frame_ready is already delivered to this object through the GUI event
    // queue. Present here instead of adding a second, compositor-controlled
    // UpdateRequest which can remain suspended after a workspace switch.
    present_latest_frame();
}

void CpcDisplayRenderer::set_unthrottled(bool enabled)
{
    unthrottled = enabled;
}

void CpcDisplayRenderer::present_scheduled_frame()
{
    // MainWindow schedules a fresh presentation on the next exposure.
    if (!window.isExposed()) return;

    if (QApplication::activeModalWidget() || QGuiApplication::modalWindow()) {
        // A modal window can obscure the CPC surface. Let the window system
        // schedule the swap and retry in case it defers the update until the
        // dialog closes.
        window.requestUpdate();
        presentation_timer.start();
        return;
    }

    present_latest_frame();
}

void CpcDisplayRenderer::create_gl_objects()
{
    const GLuint default_framebuffer = context->defaultFramebufferObject();
    glBindFramebuffer(GL_FRAMEBUFFER, default_framebuffer);
    if (!select_default_color_buffer(default_framebuffer)) {
        throw std::runtime_error(
            "The window default framebuffer has no color buffer.");
    }
    window_width = 0;
    window_height = 0;
    update_viewport();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_RASTERIZER_DISCARD);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    source_textures[0] = new Texture(CRTC::VideoWidth, CRTC::VideoHeight);
    vbo = new VBO(0, 0, 2, 2, true);

    Resources resources;

    const auto read_source = [&resources](const char *name) {
        const auto& resource = resources.get_plain(name);
        std::string source(resource.get_size(), '\0');
        resource.read(source.data(), source.size());
        return source;
    };
    const std::string common = "#version 330\n" + read_source("shaders/crt.glsl") + "\n";
    ShaderData shader_data;
    shader_data.read_program(resources.get_plain("shaders/crt.vert"), ShaderData::ProgramVertex);
    const auto load_fragment = [&](const char *name) {
        const std::string source = common + read_source(name);
        const MemoryReader data(name, source.data(), source.size());
        shader_data.read_program(data, ShaderData::ProgramFragment);
    };
    const auto load_post = [&](PostFxProgram& program, const char *name, bool ctm) {
        load_fragment(name);
        program.shader = new Shader(shader_data);
        Shader& shader = *program.shader;
        shader.activate();
        shader.set_value(shader.get_location("tex"), 0);
        program.time = shader.get_location("time");
        program.rgb_shift = shader.get_location("rgb_shift");
        program.snow = shader.get_location("snow");
        program.long_wave_distortion = shader.get_location("long_wave_distortion");
        program.short_wave_distortion = shader.get_location("short_wave_distortion");
        program.contrast = shader.get_location("contrast");
        program.brightness = shader.get_location("brightness");
        program.cornersize = shader.get_location("cornersize");
        program.cornersmooth = shader.get_location("cornersmooth");
        program.curvature = shader.get_location("curvature");
        program.horizontal_aperture = shader.get_location("horizontal_aperture");
        program.show_beam = shader.get_location("show_beam");
        program.beam_position = shader.get_location("beam_position");
        if (ctm) {
            program.face = shader.get_location("ctm_face_mm");
            program.lattice = shader.get_location("ctm_lattice");
            program.controls = shader.get_location("ctm_controls");
            program.ctm_raster_bypass = shader.get_location("ctm_raster_bypass");
            program.ctm_gaussian_fwhm = shader.get_location("ctm_gaussian_fwhm");
        } else {
            program.scanline_intensity = shader.get_location("scanline_intensity");
            program.use_phosphor = shader.get_location("use_phosphor");
            program.phosphor_colour = shader.get_location("phosphor_colour");
            program.gt_beam_fwhm = shader.get_location("gt_beam_fwhm");
        }
    };
    load_post(ctm_post, "shaders/ctm.frag", true);
    load_post(gt_post, "shaders/gt.frag", false);

    try {
        load_fragment("shaders/phosphor.frag");
        phosphor_shader = new Shader(shader_data);
        phosphor_shader->activate();
        phosphor_shader->set_value(phosphor_shader->get_location("tex"), 0);
        phosphor_shader->set_value(phosphor_shader->get_location("previous"), 1);
        phosphor_monochrome_location = phosphor_shader->get_location("monochrome");
        phosphor_brightness_location = phosphor_shader->get_location("brightness");
        phosphor_rgb_shift_location = phosphor_shader->get_location("rgb_shift");
        source_textures[1] = new Texture(CRTC::VideoWidth, CRTC::VideoHeight);
        create_phosphor_buffer();
    } catch (const std::exception& e) {
        qWarning() << "Phosphor persistence unavailable:" << e.what();
        delete_phosphor_objects();
    }

    glBindFramebuffer(GL_FRAMEBUFFER, default_framebuffer);
}

void CpcDisplayRenderer::create_phosphor_buffer()
{
    glGenTextures(1, &phosphor_texture);
    glBindTexture(GL_TEXTURE_2D, phosphor_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, CRTC::VideoWidth, CRTC::VideoHeight,
                 0, GL_RGBA, GL_HALF_FLOAT, nullptr);

    glGenFramebuffers(1, &phosphor_framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, phosphor_framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, phosphor_texture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("Could not create the phosphor integration framebuffer.");
    }
}

void CpcDisplayRenderer::delete_phosphor_objects()
{
    if (phosphor_framebuffer) glDeleteFramebuffers(1, &phosphor_framebuffer);
    if (phosphor_texture) glDeleteTextures(1, &phosphor_texture);
    phosphor_framebuffer = 0;
    phosphor_texture = 0;
    phosphor_sequence = 0;
    delete phosphor_shader;
    phosphor_shader = nullptr;
    delete source_textures[1];
    source_textures[1] = nullptr;
    source_sequences[1] = 0;
}

void CpcDisplayRenderer::delete_gl_objects()
{
    delete_phosphor_objects();
    delete vbo;
    vbo = nullptr;
    delete gt_post.shader;
    gt_post.shader = nullptr;
    delete ctm_post.shader;
    ctm_post.shader = nullptr;
    delete source_textures[0];
    source_textures[0] = nullptr;
    source_sequences[0] = 0;
}

void CpcDisplayRenderer::abandon_gl_objects()
{
    if (vbo) vbo->abandon();
    if (gt_post.shader) gt_post.shader->abandon();
    if (ctm_post.shader) ctm_post.shader->abandon();
    if (phosphor_shader) phosphor_shader->abandon();
    for (Texture *source : source_textures) {
        if (source) source->abandon();
    }
    phosphor_framebuffer = 0;
    phosphor_texture = 0;
    delete_gl_objects();
}

void CpcDisplayRenderer::update_viewport()
{
    const QSize pixel_size = window.size() * window.devicePixelRatio();
    const int width = pixel_size.width();
    const int height = pixel_size.height();
    if (width <= 0 || height <= 0 ||
        (width == window_width && height == window_height)) return;
    window_width = width;
    window_height = height;
    glViewport(0, 0, window_width, window_height);
}

bool CpcDisplayRenderer::render(const CpcFrameExchange::AcquiredFrame& acquired)
{
    const CpcPresentationFrame& frame = *acquired.frame;
    if (!context->makeCurrent(&window)) {
        report_error("OpenGL rendering failed",
                     "Could not make the OpenGL context current.");
        return false;
    }
    const GLuint default_framebuffer = context->defaultFramebufferObject();
    glBindFramebuffer(GL_FRAMEBUFFER, default_framebuffer);
    if (!select_default_color_buffer(default_framebuffer)) {
        context->doneCurrent();
        report_error("OpenGL rendering failed",
                     "The window default framebuffer has no color buffer.");
        return false;
    }
    update_viewport();
    glActiveTexture(GL_TEXTURE0);
    const bool use_phosphor = bind_display_texture(acquired, default_framebuffer);
    glClear(GL_COLOR_BUFFER_BIT);
    const bool ctm_selected = frame.monitor_type == MonitorType::CtmColour;
    const PostFxProgram& program = ctm_selected ? ctm_post : gt_post;
    Shader& shader = *program.shader;
    shader.activate();
    shader.set_value(program.time, frame.timer);
    shader.set_value(program.rgb_shift, frame.rgb_shift);
    shader.set_value(program.snow, frame.monitor_snow);
    shader.set_value(program.long_wave_distortion, frame.long_wave_distortion);
    shader.set_value(program.short_wave_distortion, frame.short_wave_distortion);
    shader.set_value(program.contrast, frame.contrast);
    shader.set_value(program.brightness, frame.brightness);
    shader.set_value(program.cornersize, frame.cornersize);
    shader.set_value(program.cornersmooth, frame.cornersmooth);
    shader.set_value(program.curvature, frame.curvature);
    const float aperture_width = static_cast<float>(frame.aperture.width);
    shader.set_value(program.horizontal_aperture,
        (frame.aperture.center - aperture_width * 0.5f) / CRTC::VideoWidth, aperture_width / CRTC::VideoWidth);
    shader.set_value(program.show_beam, frame.show_beam);
    shader.set_value(program.beam_position, frame.beam_x, frame.beam_y);
    if (ctm_selected) {
        const auto& ctm = frame.ctm_mask;
        shader.set_value(program.face, ctm.face_width_mm, ctm.face_height_mm);
        shader.set_value(program.lattice, ctm.pitch_x_mm, ctm.pitch_y_mm, ctm.element_width, ctm.element_height);
        shader.set_value(program.controls, ctm.stagger, ctm.strength, ctm.white_level);
        shader.set_value(program.ctm_raster_bypass, ctm.raster_bypass);
        shader.set_value(program.ctm_gaussian_fwhm, ctm.gaussian_fwhm);
    } else {
        shader.set_value(program.scanline_intensity, 1.0f - frame.scanline_intensity);
        shader.set_value(program.use_phosphor, use_phosphor);
        const auto& colour = GtPhosphorColours[static_cast<size_t>(frame.monitor_type)];
        shader.set_value(program.phosphor_colour, colour[0], colour[1], colour[2]);
        shader.set_value(program.gt_beam_fwhm, frame.gt_beam_fwhm);
    }
    vbo->render();
    return true;
}

void CpcDisplayRenderer::bind_source_texture(unsigned int index, const CpcPresentationFrame& frame)
{
    if (source_sequences[index] == frame.sequence) {
        source_textures[index]->activate();
    } else {
        source_textures[index]->set_sub_image(0, 0, CRTC::VideoWidth, CRTC::VideoHeight, frame.pixels.data());
        source_sequences[index] = frame.sequence;
    }
}

bool CpcDisplayRenderer::bind_display_texture(
    const CpcFrameExchange::AcquiredFrame& acquired, GLuint default_framebuffer)
{
    const CpcPresentationFrame& current = *acquired.frame;
    const CpcPresentationFrame *previous = acquired.previous;
    if (!phosphor_shader || !previous || !current.phosphor_persistence) {
        const unsigned int index = source_sequences[1] == current.sequence ? 1 : 0;
        bind_source_texture(index, current);
        return false;
    }

    if (phosphor_sequence != current.sequence) {
        // Reuse the previous upload at normal cadence. If the GUI skipped
        // frames, fetch both adjacent CPC frames from the exchange.
        const unsigned int current_index =
            (source_sequences[0] == previous->sequence || source_sequences[1] == current.sequence) ? 1 : 0;
        bind_source_texture(current_index, current);
        glActiveTexture(GL_TEXTURE1);
        bind_source_texture(1 - current_index, *previous);

        glBindFramebuffer(GL_FRAMEBUFFER, phosphor_framebuffer);
        glViewport(0, 0, CRTC::VideoWidth, CRTC::VideoHeight);
        glDisable(GL_BLEND);
        phosphor_shader->activate();
        const bool monochrome = current.monitor_type != MonitorType::CtmColour;
        phosphor_shader->set_value(phosphor_monochrome_location, monochrome);
        if (monochrome) {
            phosphor_shader->set_value(phosphor_brightness_location, current.brightness);
        }
        phosphor_shader->set_value(phosphor_rgb_shift_location, current.rgb_shift);
        vbo->render();

        glBindTexture(GL_TEXTURE_2D, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, default_framebuffer);
        glViewport(0, 0, window_width, window_height);
        glEnable(GL_BLEND);
        glActiveTexture(GL_TEXTURE0);
        phosphor_sequence = current.sequence;
    }

    glBindTexture(GL_TEXTURE_2D, phosphor_texture);
    return true;
}

void CpcDisplayRenderer::save_display_screenshot(const std::string& filename)
{
    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT, viewport);
    QImage image(viewport[2], viewport[3], QImage::Format_RGBA8888);
    if (image.isNull()) {
        report_error("Cannot save screenshot",
                     "Cannot allocate the display screenshot image.");
        return;
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(viewport[0], viewport[1], viewport[2], viewport[3],
                 GL_RGBA, GL_UNSIGNED_BYTE, image.bits());
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    image = image.flipped(Qt::Vertical);
#else
    image = image.mirrored(false, true);
#endif
    if (!image.save(QString::fromUtf8(filename.c_str()), "PNG")) {
        report_error("Cannot save screenshot",
                     "Cannot write the PNG screenshot file.");
    }
}

void CpcDisplayRenderer::report_error(
    const char *title, const std::string& message)
{
    emit message_box_requested({MessageBoxIcon::Critical, title, message});
}
