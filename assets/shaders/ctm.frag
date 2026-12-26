uniform vec2 ctm_face_mm;
uniform vec4 ctm_lattice;   // X and Y pitch in mm, width and height as fractions of pitch.
uniform vec4 ctm_controls;  // Stagger, mask strength, linear white level and beam height fraction.

vec3 ctm_mask(vec2 face, vec2 dx, vec2 dy, vec3 width, vec3 height) {
    // Bound the number of harmonics for extreme magnification by widening
    // that axis's footprint. At normal scales this leaves the Jacobian intact.
    float determinant = max(abs(dx.x * dy.y - dx.y * dy.x), 1.0e-12);
    vec2 support = 0.5 * (abs(dx.yx) + abs(dy.yx)) / determinant;
    vec2 expand = max(support / CrtMaxHarmonic, 1.0);
    dx *= expand;
    dy *= expand;
    ivec2 count = ivec2(floor(min(support, CrtMaxHarmonic) * vec2(2.0, 1.0)));
    vec3 phase_x = vec3(face.x) - vec3(0.18, 0.50, 0.82);
    vec3 modulation = vec3(0.0);

    // At vertical frequency zero the odd horizontal harmonics cancel,
    // because each pair has two equally spaced RGB groups.
    for (int ix = 2; ix <= count.x; ix += 2) {
        float x = 0.5 * float(ix);
        float weight = crt_filter(x * vec2(dx.x, dy.x));
        modulation += (2.0 * weight) * crt_sinc(x * width) * cos((2.0 * Pi * x) * phase_x);
    }
    for (int iy = 1; iy <= count.y; ++iy) {
        float y = float(iy);
        vec3 vertical = crt_sinc(y * height);
        for (int ix = -count.x; ix <= count.x; ++ix) {
            vec2 frequency = vec2(0.5 * float(ix), y);
            float weight = crt_filter(vec2(dot(frequency, dx), dot(frequency, dy)));
            if (weight > 0.0) {
                vec3 phase = (2.0 * Pi) * (frequency.x * phase_x + y * face.y);
                float stagger = (2.0 * Pi) * y * ctm_controls.x;
                float parity = (ix & 1) == 0 ? 1.0 : -1.0;
                modulation += weight * vertical * crt_sinc(frequency.x * width) *
                              (cos(phase) + parity * cos(phase - stagger));
            }
        }
    }
    return modulation * width * height;
}

vec3 ctm_drive(vec3 colour) {
    return ctm_controls.z * to_linear(crt_picture(colour, vec3(1.0)));
}

vec3 ctm_reconstruct(vec3 colour, vec2 face, vec2 dx, vec2 dy, float line, vec2 line_gradient) {
    vec3 drive = ctm_drive(colour);
    if (scanline_intensity != 1.0) {
        // Average the light emitted at the original lit and interline drive
        // levels. Applying the transfer to their average would change energy.
        float beam = crt_beam(line, line_gradient, ctm_controls.w);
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
    return to_display(drive);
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

    vec2 xy = crt_signal_uv(tex_coord);
    vec3 colour = crt_sample_rgb(xy, texture_size);
    colour += vec3(crt_noise(xy));
    colour = ctm_reconstruct(colour, mask_position, mask_dx, mask_dy, line, line_gradient);
    crt_output(colour, xy, face_uv, texture_size);
}
