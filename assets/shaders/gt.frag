uniform bool use_phosphor;
uniform vec3 phosphor_colour;
uniform float gt_beam_fwhm;

const float GtFwhmToSigma = 0.4246609;
const float GtGaussianPeak = 0.39894228;
const float GtMeanWhite = 0.60;

float gt_structure_with_headroom(float structure, float sigma, float mean_white) {
    if (structure == 0.0 || mean_white == 0.0) return structure;
    // The periodic Gaussian peaks at a row centre. Bound its excess over
    // unit DC with Fourier coefficients q^(n*n) and a geometric tail.
    float q = exp(-2.0 * Pi * Pi * sigma * sigma);
    float q4 = q * q * q * q;
    float q9 = q4 * q4 * q;
    float q16 = q4 * q4 * q4 * q4;
    float tail = q16 * q9 / (1.0 - q9 * q * q);
    float peak_excess = 2.0 * (q + q4 + q9 + q16 + tail);
    return min(structure, (0.99999 / mean_white - 1.0) / peak_excess);
}

float gt_gaussian_cdf(float distance, float sigma) {
    // Abramowitz and Stegun 7.1.26, evaluated as a Gaussian CDF.
    float x = abs(distance) * 0.70710678 / sigma;
    float t = 1.0 / (1.0 + 0.3275911 * x);
    float tail = (((((1.061405429 * t - 1.453152027) * t + 1.421413741) * t
                    - 0.284496736) * t + 0.254829592) * t) * exp(-x * x);
    return distance < 0.0 ? 0.5 * tail : 1.0 - 0.5 * tail;
}

float gt_texel_light(int column, int row, vec2 texture_size, float black_toe) {
    // Match the repeating source texture at the horizontal seam.
    ivec2 pixel = ivec2(int(mod(float(column), texture_size.x)), row);
    if (use_phosphor) return texelFetch(tex, pixel, 0).r;
    return gt_light(gt_texel_signal(tex, pixel, texture_size), black_toe);
}

float gt_row_light(float source_x, int row, vec2 texture_size, bool interpolate, float noise, float black_toe) {
    // Convert before interpolation in both paths, including at a black/white edge.
    int column = int(floor(source_x + (interpolate ? 0.0 : 0.5)));
    float light = gt_texel_light(column, row, texture_size, black_toe);
    if (interpolate) {
        light = mix(light, gt_texel_light(column + 1, row, texture_size, black_toe), fract(source_x));
    }
    if (noise == 0.0) return light;

    // Snow remains signal noise after history and source sampling.
    float corrected_drive = pow(light, 1.0 / GtDriveExponent);
    float signal = corrected_drive / mix(1.0 / black_toe, 1.0, corrected_drive);
    return gt_light(signal + noise, black_toe);
}

void main() {
    vec2 texture_size = vec2(textureSize(tex, 0));
    vec2 face_uv = mix(tex_coord, curve(tex_coord), curvature);
    float line = face_uv.y * texture_size.y;
    vec2 gradient = vec2(dFdx(line), dFdy(line));
    vec2 xy = crt_signal_uv(tex_coord, face_uv);
    vec2 signal_dx = dFdx(xy) * texture_size;
    vec2 signal_dy = dFdy(xy) * texture_size;
    bool interpolate = max(dot(signal_dx, signal_dx), dot(signal_dy, signal_dy)) <= 1.0;
    float source_x = xy.x * texture_size.x - 0.5;
    if (outside_texture(face_uv)) {
        fragment_color = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    float optical_sigma = gt_beam_fwhm * GtFwhmToSigma;
    // A Gaussian approximation to the projected pixel low-pass adds variance
    // along both framebuffer axes, keeping the filter smooth as pixel size changes.
    float sigma = sqrt(optical_sigma * optical_sigma + 0.25 * dot(gradient, gradient));
    float step_size = max(abs(gradient.x), abs(gradient.y));
    // Suppress the remaining raster carrier at its local Nyquist limit.
    float structure = (1.0 - scanline_intensity) * (1.0 - smoothstep(0.20, 0.50, step_size));
    float gain = GtMeanWhite * clamp(contrast, 0.0, 2.0);
    float mean_white = gain / (1.0 - GtMeanWhite + gain);
    structure = gt_structure_with_headroom(structure, sigma, mean_white);

    float radius = 5.0 * sigma + 0.5;
    int first_row = int(ceil(line - 0.5 - radius));
    int last_row = int(floor(line - 0.5 + radius));
    float noise = crt_noise(xy);
    float black_toe = gt_black_toe();
    float light = 0.0;
    for (int row = first_row; row <= last_row; ++row) {
        float distance = line - (float(row) + 0.5);
        // A one-line box convolved with the same Gaussian removes the raster
        // carrier at zero structure while keeping the contributions of each row.
        float average = gt_gaussian_cdf(distance + 0.5, sigma) - gt_gaussian_cdf(distance - 0.5, sigma);
        float relative = distance / sigma;
        float beam = (GtGaussianPeak / sigma) * exp(-0.5 * relative * relative);
        float weight = mix(average, beam, structure);
        int source_row = clamp(row, 0, int(texture_size.y) - 1);
        light += weight * gt_row_light(source_x, source_row, texture_size, interpolate, noise, black_toe);
    }
    vec3 emission = (mean_white * light) * to_linear(phosphor_colour);
    crt_output(to_display(emission), xy, face_uv, texture_size);
}
