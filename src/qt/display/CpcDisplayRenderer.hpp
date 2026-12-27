#ifndef CPCDISPLAYRENDERER_HPP
#define CPCDISPLAYRENDERER_HPP

#include "CpcFrameExchange.hpp"
#include "MessageBoxRequest.hpp"
#include "Shader.hpp"

#include <QObject>
#include <QTimer>

#include <array>

class CpcDisplayWindow;
class QOpenGLContext;
class Texture;
class VBO;

class CpcDisplayRenderer final : public QObject
{
    Q_OBJECT

signals:
    void message_box_requested(MessageBoxRequest request);

public:
    CpcDisplayRenderer(CpcDisplayWindow& window,
                       CpcFrameExchange& frame_exchange,
                       QObject *parent = nullptr);
    ~CpcDisplayRenderer() override;

    bool initialize();
    void shutdown();
    void set_unthrottled(bool enabled);

public slots:
    void schedule_frame();
    void present_latest_frame();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    CpcDisplayWindow& window;
    CpcFrameExchange& frame_exchange;
    QTimer presentation_timer;
    bool unthrottled = false;
    QOpenGLContext *context = nullptr;
    std::array<Texture *, 2> source_textures{};
    std::array<std::uint64_t, 2> source_sequences{};
    Shader *phosphor_shader = nullptr;
    VBO *vbo = nullptr;
    int window_width = 0;
    int window_height = 0;
    bool initialized = false;
    GLuint phosphor_texture = 0;
    GLuint phosphor_framebuffer = 0;
    std::uint64_t phosphor_sequence = 0;

    struct PostFxProgram {
        Shader *shader = nullptr;
        Shader::ID use_phosphor = -1;
        Shader::ID time = -1;
        Shader::ID phosphor_colour = -1;
        Shader::ID gt_beam_fwhm = -1;
        Shader::ID scanline_intensity = -1;
        Shader::ID rgb_shift = -1;
        Shader::ID snow = -1;
        Shader::ID long_wave_distortion = -1;
        Shader::ID short_wave_distortion = -1;
        Shader::ID contrast = -1;
        Shader::ID brightness = -1;
        Shader::ID cornersize = -1;
        Shader::ID cornersmooth = -1;
        Shader::ID curvature = -1;
        Shader::ID horizontal_aperture = -1;
        Shader::ID show_beam = -1;
        Shader::ID beam_position = -1;
        Shader::ID face = -1;
        Shader::ID lattice = -1;
        Shader::ID controls = -1;
        Shader::ID ctm_raster_bypass = -1;
        Shader::ID ctm_gaussian_fwhm = -1;
    };
    PostFxProgram gt_post;
    PostFxProgram ctm_post;
    Shader::ID phosphor_monochrome_location = -1;
    Shader::ID phosphor_brightness_location = -1;
    Shader::ID phosphor_rgb_shift_location = -1;

    void create_gl_objects();
    void create_phosphor_buffer();
    void delete_phosphor_objects();
    void delete_gl_objects();
    void abandon_gl_objects();
    void update_viewport();
    void present_scheduled_frame();
    bool render(const CpcFrameExchange::AcquiredFrame& acquired);
    bool bind_display_texture(const CpcFrameExchange::AcquiredFrame& acquired, GLuint default_framebuffer);
    void bind_source_texture(unsigned int index, const CpcPresentationFrame& frame);
    void save_display_screenshot(const std::string& filename);
    void report_error(const char *title, const std::string& message);
};

#endif // CPCDISPLAYRENDERER_HPP
