// Composed with crt.glsl for shared noise, curvature and corner functions.
uniform vec2 ctm_face_mm;
uniform vec4 ctm_lattice;   // X and Y pitch in mm, width and height as fractions of pitch.
uniform vec3 ctm_controls;  // Stagger, mask strength and linear white level.
uniform bool ctm_raster_bypass;
uniform float ctm_gaussian_fwhm;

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

vec3 ctm_slot_width() {
    return min(ctm_lattice.z * vec3(0.96, 1.0, 1.04), vec3(0.31));
}

vec3 ctm_slot_height() {
    return min(ctm_lattice.w * vec3(0.90, 1.0, 1.12), vec3(0.98));
}

vec3 ctm_mask_only(vec3 colour, vec2 face, vec2 dx, vec2 dy) {
    vec3 drive = ctm_drive(colour);
    // The second RGB triad is vertically displaced. Width and height are
    // optical estimates from the lit face, with the blue elements slightly larger.
    vec3 width = ctm_slot_width();
    vec3 height = ctm_slot_height();
    vec3 average = width * height;
    if (ctm_controls.y > 0.0) {
        vec3 modulation = ctm_mask(face, dx, dy, width, height);
        // Zero-mean modulation in linear light, bounded by SDR highlight headroom.
        vec3 amplitude = min(drive / average, (1.0 - drive) / (1.0 - average));
        drive = clamp(drive + modulation * amplitude * ctm_controls.y, 0.0, 1.0);
    }
    return ctm_to_display(drive);
}

vec3 ctm_normal_tail(vec3 distance) {
    // Abramowitz and Stegun 7.1.26. Argument is in standard deviations.
    vec3 z = distance * 0.70710678;
    vec3 t = 1.0 / (1.0 + 0.3275911 * z);
    return 0.5 * (((((1.061405429 * t - 1.453152027) * t + 1.421413741) * t
                       - 0.284496736) * t + 0.254829592) * t) * exp(-z * z);
}

void ctm_slot_fourier_coefficients(vec3 extent, float sigma, out vec3 coefficients[4]) {
    for (int harmonic = 0; harmonic < 4; ++harmonic) {
        float n = float(harmonic + 1);
        float spread = exp(-2.0 * Pi * Pi * n * n * sigma * sigma);
        coefficients[harmonic] = (2.0 * spread) * ctm_sinc(n * extent);
    }
}

vec3 ctm_slot_fourier(vec3 position, vec3 extent, vec3 coefficients[4]) {
    vec3 phase = fract(position + 0.5) - 0.5;
    vec3 coverage = vec3(1.0);
    for (int harmonic = 0; harmonic < 4; ++harmonic) {
        float n = float(harmonic + 1);
        coverage += coefficients[harmonic] * cos((2.0 * Pi * n) * phase);
    }
    return clamp(extent * coverage, 0.0, 1.0);
}

vec3 ctm_slot_cdf(vec3 position, vec3 extent, float sigma) {
    vec3 phase = fract(position + 0.5) - 0.5;
    // The nearest interval and its two neighbours cover the supported widths
    // to within the Gaussian tails beyond five standard deviations.
    vec3 near_centre = abs(phase);
    vec3 far_centre = 1.0 - near_centre;
    vec3 opposite_centre = 1.0 + near_centre;
    vec3 half_extent = 0.5 * extent;
    vec3 inside = (half_extent - near_centre) / sigma;
    vec3 tail = ctm_normal_tail(abs(inside));
    vec3 near = mix(tail, 1.0 - tail, greaterThanEqual(inside, vec3(0.0)))
              - ctm_normal_tail((near_centre + half_extent) / sigma);
    // Both neighbouring intervals start at least half a period away.
    vec3 far = ctm_normal_tail((far_centre - half_extent) / sigma)
             - ctm_normal_tail((far_centre + half_extent) / sigma);
    vec3 opposite = ctm_normal_tail((opposite_centre - half_extent) / sigma)
                  - ctm_normal_tail((opposite_centre + half_extent) / sigma);
    return clamp(near + far + opposite, 0.0, 1.0);
}

vec3 ctm_gaussian(vec2 xy, vec2 signal_dx, vec2 signal_dy, vec2 texture_size,
                  vec2 face, vec2 dx, vec2 dy, float line, vec2 line_gradient) {
    float beam_sigma = clamp(ctm_gaussian_fwhm, 0.60, 1.20) * 0.4246609;
    // Approximate the projected output footprint by separable face-space
    // Gaussians, at 0.75 output pixels. Multiply the optical beam by the
    // rectangular mask inside this filter, using the Gaussian product identity.
    float filter_y = max(0.75 * length(line_gradient), 0.00001);
    float sigma = length(vec2(beam_sigma, filter_y));
    float mean_shift = (filter_y / sigma) * (filter_y / sigma);
    float mask_per_row = (ctm_face_mm.y / ctm_lattice.y) / texture_size.y;
    float slot_sigma_y = beam_sigma * filter_y / sigma * mask_per_row;
    float slot_sigma_x = max(0.375 * length(vec2(dx.x, dy.x)), 0.00001);

    vec3 width = ctm_slot_width();
    vec3 height = ctm_slot_height();
    vec3 phase_x = (face.x - vec3(0.18, 0.50, 0.82)) * 0.5;
    float strength = ctm_controls.y;
    vec3 area = width * height;
    vec3 even_x = vec3(0.0);
    vec3 odd_x = vec3(0.0);
    if (strength > 0.0) {
        if (slot_sigma_x >= 0.20) {
            vec3 horizontal[4];
            ctm_slot_fourier_coefficients(width * 0.5, slot_sigma_x, horizontal);
            even_x = ctm_slot_fourier(phase_x, width * 0.5, horizontal) * strength / area;
            odd_x = ctm_slot_fourier(phase_x - 0.5, width * 0.5, horizontal) * strength / area;
        } else {
            even_x = ctm_slot_cdf(phase_x, width * 0.5, slot_sigma_x) * strength / area;
            odd_x = ctm_slot_cdf(phase_x - 0.5, width * 0.5, slot_sigma_x) * strength / area;
        }
    }
    // The vertical footprint is the same for every contributing raster row
    // and both stagger groups. Only their phase changes inside the gather.
    bool wide_y = slot_sigma_y >= 0.20;
    vec3 vertical[4];
    if (strength > 0.0 && wide_y) {
        ctm_slot_fourier_coefficients(height, slot_sigma_y, vertical);
    }

    // The unit-area convolved weight keeps the row energy. Truncating at
    // 5 sigma omits about 5.73e-7 of its continuous integral.
    int first_row = int(ceil(line - 0.5 - 5.0 * sigma));
    int last_row = int(floor(line - 0.5 + 5.0 * sigma));
    vec2 shift = vec2(-0.5) * rgb_shift;
    vec3 light = vec3(0.0);
    for (int row = first_row; row <= last_row; ++row) {
        float offset = float(row) + 0.5 - line;
        vec2 uv = xy + vec2(0.0, offset / texture_size.y);
        // Use the original signal gradients for the sampler's min/mag choice;
        // stepping between row centres must not alter the horizontal filter.
        vec3 colour;
        if (rgb_shift == 0.0) {
            colour = textureGrad(tex, uv, signal_dx, signal_dy).rgb;
        } else {
            colour = vec3(textureGrad(tex, uv - shift / texture_size.x, signal_dx, signal_dy).r,
                          textureGrad(tex, uv, signal_dx, signal_dy).g,
                          textureGrad(tex, uv + shift / texture_size.y, signal_dx, signal_dy).b);
        }
        colour += vec3(rand(uv * time) * snow);
        float distance = offset / sigma;
        float row_weight = (0.39894228 / sigma) * exp(-0.5 * distance * distance);
        vec3 transmission = vec3(1.0 - strength);
        if (strength > 0.0) {
            // Conditional centre of the product of the beam and output
            // footprint, then integrate the two staggered Y sublattices.
            float centre = face.y + offset * mean_shift * mask_per_row;
            if (wide_y) {
                transmission += even_x * ctm_slot_fourier(vec3(centre), height, vertical);
                transmission += odd_x * ctm_slot_fourier(vec3(centre - ctm_controls.x), height, vertical);
            } else {
                transmission += even_x * ctm_slot_cdf(vec3(centre), height, slot_sigma_y);
                transmission += odd_x * ctm_slot_cdf(vec3(centre - ctm_controls.x), height, slot_sigma_y);
            }
        }
        light += row_weight * ctm_drive(colour) * transmission;
    }
    // One gain for RGB preserves the reconstructed colour ratios at SDR limits.
    return ctm_to_display(light / max(1.0, max(light.r, max(light.g, light.b))));
}

void main() {
    vec2 texture_size = vec2(textureSize(tex, 0));
    vec2 face_uv = mix(tex_coord, curve(tex_coord), curvature);
    vec2 mask_position = (face_uv - 0.5) * ctm_face_mm / ctm_lattice.xy;
    vec2 mask_dx = dFdx(mask_position);
    vec2 mask_dy = dFdy(mask_position);
    float line = face_uv.y * texture_size.y;
    vec2 line_gradient = vec2(dFdx(line), dFdy(line));
    vec2 xy = crt_signal_uv(tex_coord, face_uv);
    vec2 signal_dx = dFdx(xy);
    vec2 signal_dy = dFdy(xy);
    if (outside_texture(face_uv)) {
        fragment_color = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec3 colour;
    if (!ctm_raster_bypass) {
        colour = ctm_gaussian(xy, signal_dx, signal_dy, texture_size,
                              mask_position, mask_dx, mask_dy, line, line_gradient);
    } else {
        vec2 shift = vec2(-0.5) * rgb_shift;
        colour = vec3(texture(tex, xy - shift / texture_size.x).r,
                      texture(tex, xy).g,
                      texture(tex, xy + shift / texture_size.y).b);
        colour += vec3(rand(xy * time) * snow);
        colour = ctm_mask_only(colour, mask_position, mask_dx, mask_dy);
    }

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
