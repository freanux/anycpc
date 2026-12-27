// Composed with post_fx.frag for its shared noise, curvature and corner functions.
uniform vec2 ctm_face_mm;
uniform vec4 ctm_lattice;   // X and Y pitch in mm, width and height as fractions of pitch.
uniform vec4 ctm_controls;  // Stagger, mask strength, linear white level and beam height fraction.

const float CtmMaxHarmonic = 12.0;

// The Fourier coefficients below describe the same rectangular apertures as
// the face lattice. The derivative projection expresses each harmonic in
// cycles per framebuffer pixel, including shear from the face warp.
vec3 ctm_sinc(vec3 cycles) {
    vec3 x = max(abs(cycles) * Pi, vec3(0.0001));
    return sin(x) / x;
}

float ctm_filter(vec2 cycles) {
    vec2 passband = max(1.0 - 2.0 * abs(cycles), 0.0);
    if (min(passband.x, passband.y) == 0.0) return 0.0;
    vec3 aperture = ctm_sinc(vec3(cycles, 0.0));
    // A triangular frequency window has a nonnegative (sinc squared)
    // spatial kernel. The output pixel box contributes the two sinc factors.
    return passband.x * passband.y * aperture.x * aperture.y;
}

float ctm_beam(float line, vec2 gradient, float height) {
    if (height >= 1.0) return 1.0;
    float step_size = max(abs(gradient.x), abs(gradient.y));
    float largest = max(step_size, 0.5 / CtmMaxHarmonic);
    gradient *= largest / max(step_size, 0.000001);
    int count = int(floor(0.5 / largest));
    float beam = height;
    for (int n = 1; n <= count; ++n) {
        float frequency = float(n);
        beam += 2.0 * height * ctm_sinc(vec3(frequency * height)).x *
                ctm_filter(gradient * frequency) * cos(2.0 * Pi * frequency * (line - 0.5));
    }
    return clamp(beam, 0.0, 1.0);
}

vec3 ctm_mask(vec2 face, vec2 dx, vec2 dy, vec3 width, vec3 height) {
    // Bound the number of harmonics for extreme magnification by widening
    // that axis's footprint. At normal scales this leaves the Jacobian intact.
    float determinant = max(abs(dx.x * dy.y - dx.y * dy.x), 1.0e-12);
    vec2 support = 0.5 * (abs(dx.yx) + abs(dy.yx)) / determinant;
    vec2 expand = max(support / CtmMaxHarmonic, 1.0);
    dx *= expand;
    dy *= expand;
    ivec2 count = ivec2(floor(min(support, CtmMaxHarmonic) * vec2(2.0, 1.0)));
    vec3 phase_x = vec3(face.x) - vec3(0.18, 0.50, 0.82);
    vec3 modulation = vec3(0.0);

    // At vertical frequency zero the odd horizontal harmonics cancel,
    // because each pair has two equally spaced RGB groups.
    for (int ix = 2; ix <= count.x; ix += 2) {
        float x = 0.5 * float(ix);
        float weight = ctm_filter(x * vec2(dx.x, dy.x));
        modulation += (2.0 * weight) * ctm_sinc(x * width) * cos((2.0 * Pi * x) * phase_x);
    }
    for (int iy = 1; iy <= count.y; ++iy) {
        float y = float(iy);
        vec3 vertical = ctm_sinc(y * height);
        for (int ix = -count.x; ix <= count.x; ++ix) {
            vec2 frequency = vec2(0.5 * float(ix), y);
            float weight = ctm_filter(vec2(dot(frequency, dx), dot(frequency, dy)));
            if (weight > 0.0) {
                vec3 phase = (2.0 * Pi) * (frequency.x * phase_x + y * face.y);
                float stagger = (2.0 * Pi) * y * ctm_controls.x;
                float parity = (ix & 1) == 0 ? 1.0 : -1.0;
                modulation += weight * vertical * ctm_sinc(frequency.x * width) *
                              (cos(phase) + parity * cos(phase - stagger));
            }
        }
    }
    return modulation * width * height;
}

vec3 ctm_to_linear(vec3 value) {
    return mix(value / 12.92, pow((value + 0.055) / 1.055, vec3(2.4)),
               greaterThan(value, vec3(0.04045)));
}

vec3 ctm_to_display(vec3 value) {
    return mix(value * 12.92, 1.055 * pow(value, vec3(1.0 / 2.4)) - 0.055,
               greaterThan(value, vec3(0.0031308)));
}

vec3 ctm_drive(vec3 colour) {
    vec3 adjusted = (colour - 0.5) * contrast + 0.5 + brightness;
    return ctm_controls.z * ctm_to_linear(clamp(adjusted, 0.0, 1.0));
}

vec3 ctm_reconstruct(vec3 colour, vec2 face, vec2 dx, vec2 dy, float line, vec2 line_gradient) {
    vec3 drive = ctm_drive(colour);
    if (scanline_intensity != 1.0) {
        // Average the light emitted at the original lit and interline drive
        // levels. Applying the transfer to their average would change energy.
        float beam = ctm_beam(line, line_gradient, ctm_controls.w);
        drive = mix(ctm_drive(colour * scanline_intensity), drive, beam);
    }

    // The second RGB triad is vertically displaced. Width and height are
    // optical estimates from the lit face, with the blue elements slightly larger.
    vec3 width = min(ctm_lattice.z * vec3(0.96, 1.0, 1.04), vec3(0.31));
    vec3 height = min(ctm_lattice.w * vec3(0.90, 1.0, 1.12), vec3(0.98));
    vec3 average = width * height;
    if (ctm_controls.y > 0.0) {
        vec3 modulation = ctm_mask(face, dx, dy, width, height);
        // Zero-mean modulation in linear light, bounded by SDR highlight headroom.
        vec3 amplitude = min(drive / average, (1.0 - drive) / (1.0 - average));
        drive = clamp(drive + modulation * amplitude * ctm_controls.y, 0.0, 1.0);
    }
    return ctm_to_display(drive);
}

void main() {
    vec2 texture_size = vec2(textureSize(tex, 0));
    vec2 face_uv = mix(tex_coord, curve(tex_coord), curvature);
    vec2 mask_position = (face_uv - 0.5) * ctm_face_mm / ctm_lattice.xy;
    vec2 mask_dx = dFdx(mask_position);
    vec2 mask_dy = dFdy(mask_position);
    float line = face_uv.y * texture_size.y;
    vec2 line_gradient = vec2(dFdx(line), dFdy(line));
    if (outside_texture(face_uv)) {
        fragment_color = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec2 xy = crt_signal_uv(tex_coord, face_uv);

    vec2 shift = vec2(-0.5) * rgb_shift;
    vec3 colour = vec3(texture(tex, xy - shift / texture_size.x).r,
                       texture(tex, xy).g,
                       texture(tex, xy + shift / texture_size.y).b);
    colour += vec3(rand(xy * time) * snow);
    colour = ctm_reconstruct(colour, mask_position, mask_dx, mask_dy, line, line_gradient);

    if (show_beam) {
        vec2 pixel_position = xy * texture_size;
        vec2 distance_px = abs(pixel_position - beam_position);
        float distance_x = distance_px.x / max(fwidth(pixel_position.x), 0.0001);
        float distance_y = distance_px.y / max(fwidth(pixel_position.y), 0.0001);
        float vertical_line = 1.0 - smoothstep(0.25, 0.75, distance_x);
        float horizontal_line = 1.0 - smoothstep(0.25, 0.75, distance_y);
        float vertical_dots = 1.0 - step(0.5, mod(floor(gl_FragCoord.y), 2.0));
        float horizontal_dots = 1.0 - step(0.5, mod(floor(gl_FragCoord.x), 2.0));
        float beam = max(vertical_line * vertical_dots, horizontal_line * horizontal_dots);
        colour = mix(colour, vec3(0.9), beam);
    }
    fragment_color = vec4(colour * corner(face_uv), 1.0);
}
