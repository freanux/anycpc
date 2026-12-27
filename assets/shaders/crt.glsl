uniform sampler2D tex;
uniform float time;
uniform float scanline_intensity;
uniform float rgb_shift;
uniform float snow;
uniform float long_wave_distortion;
uniform float short_wave_distortion;
uniform float contrast;
uniform float brightness;
uniform float cornersize;
uniform float cornersmooth;
uniform float curvature;
uniform vec2 horizontal_aperture; // Normalized raw left edge and width.
uniform bool show_beam;
uniform vec2 beam_position;

in vec2 tex_coord;
in vec2 aspect;

layout(location = 0) out vec4 fragment_color;

const float Pi = 3.14159265358979323846;

vec3 mod289(vec3 x) {
  return x - floor(x * (1.0 / 289.0)) * 289.0;
}

vec2 mod289(vec2 x) {
  return x - floor(x * (1.0 / 289.0)) * 289.0;
}

vec3 permute(vec3 x) {
  return mod289(((x * 34.0) + 1.0) * x);
}

float snoise(vec2 v) {
	const vec4 C = vec4(
		0.211324865405187,
		0.366025403784439,
		-0.577350269189626,
		0.024390243902439
	);

	vec2 i  = floor(v + dot(v, C.yy) );
	vec2 x0 = v - i + dot(i, C.xx);

	vec2 i1;
	i1 = ((x0.x > x0.y) ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
	vec4 x12 = x0.xyxy + C.xxzz;
	x12.xy -= i1;

	i = mod289(i);
	vec3 p = permute(permute(i.y + vec3(0.0, i1.y, 1.0)) + i.x + vec3(0.0, i1.x, 1.0));

	vec3 m = max(0.5 - vec3(dot(x0, x0), dot(x12.xy, x12.xy), dot(x12.zw, x12.zw)), 0.0);
	m = m * m;
	m = m * m;

	vec3 x = 2.0 * fract(p * C.www) - 1.0;
	vec3 h = abs(x) - 0.5;
	vec3 ox = floor(x + 0.5);
	vec3 a0 = x - ox;

	m *= 1.79284291400159 - 0.85373472095314 * (a0 * a0 + h * h);

	vec3 g;
	g.x  = a0.x  * x0.x  + h.x  * x0.y;
	g.yz = a0.yz * x12.xz + h.yz * x12.yw;
	return 130.0 * dot(m, g);
}

float corner(vec2 coord) {
  coord = (coord - vec2(0.5)) + vec2(0.5);
  coord = min(coord, vec2(1.0) - coord) * aspect;
  vec2 cdist = vec2(cornersize);
  coord = (cdist - min(coord, cdist));
  float dist = sqrt(dot(coord, coord));
  return clamp((cdist.x - dist) * cornersmooth, 0.0, 1.0);
}

float rand(vec2 co) {
	return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

vec2 curve(vec2 uv) {
    uv = (uv - 0.5) * 2.0;
	uv *= 1.1;
	uv.x *= 1.0 + pow((abs(uv.y) / 5.0), 2.0);
	uv.y *= 1.0 + pow((abs(uv.x) / 4.0), 2.0);
	uv = (uv / 2.0) + 0.5;
	uv = uv * 0.92 + 0.04;
	return uv;
}

bool outside_texture(vec2 uv) {
    return uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0;
}

const float CrtMaxHarmonic = 12.0;

// The Fourier coefficients below describe the same rectangular apertures as
// the face lattice. The derivative projection expresses each harmonic in
// cycles per framebuffer pixel, including shear from the face warp.
vec3 crt_sinc(vec3 cycles) {
    vec3 x = max(abs(cycles) * Pi, vec3(0.0001));
    return sin(x) / x;
}

float crt_filter(vec2 cycles) {
    vec2 passband = max(1.0 - 2.0 * abs(cycles), 0.0);
    if (min(passband.x, passband.y) == 0.0) return 0.0;
    vec3 aperture = crt_sinc(vec3(cycles, 0.0));
    // A triangular frequency window has a nonnegative (sinc squared)
    // spatial kernel. The output pixel box contributes the two sinc factors.
    return passband.x * passband.y * aperture.x * aperture.y;
}

float crt_beam(float line, vec2 gradient, float height) {
    if (height >= 1.0) return 1.0;
    float step_size = max(abs(gradient.x), abs(gradient.y));
    float largest = max(step_size, 0.5 / CrtMaxHarmonic);
    gradient *= largest / max(step_size, 0.000001);
    int count = int(floor(0.5 / largest));
    float beam = height;
    for (int n = 1; n <= count; ++n) {
        float frequency = float(n);
        beam += 2.0 * height * crt_sinc(vec3(frequency * height)).x *
                crt_filter(gradient * frequency) * cos(2.0 * Pi * frequency * (line - 0.5));
    }
    return clamp(beam, 0.0, 1.0);
}

vec3 to_linear(vec3 value) {
    return mix(value / 12.92, pow((value + 0.055) / 1.055, vec3(2.4)),
               greaterThan(value, vec3(0.04045)));
}

vec3 to_display(vec3 value) {
    return mix(value * 12.92, 1.055 * pow(value, vec3(1.0 / 2.4)) - 0.055,
               greaterThan(value, vec3(0.0031308)));
}

vec2 crt_signal_uv(vec2 uv, vec2 face_uv) {
    float yt = uv.y - time;
    float offset = snoise(vec2(yt * 3.0, 0.0)) * 0.2;
    offset = offset * offset * offset * long_wave_distortion * long_wave_distortion;
    offset += snoise(vec2(yt * 50.0, 0.0)) * short_wave_distortion * 0.001;
    // Keep distortion in full-raster units and wrap at the raw texture edge.
    float raw_x = horizontal_aperture.x + uv.x * horizontal_aperture.y;
    float crop = 1.0 - horizontal_aperture.y;
    vec2 xy = vec2(fract(raw_x + offset) - horizontal_aperture.x + crop * uv.x, uv.y);
    xy = mix(xy, curve(xy), curvature);
    // Only the face position is scaled. The difference from the face is signal distortion.
    xy.x += horizontal_aperture.x - crop * face_uv.x;
    return xy;
}

vec2 crt_rgb_shift() {
    return vec2(-0.5) * rgb_shift;
}

vec3 crt_sample_rgb(vec2 xy, vec2 texture_size) {
    vec2 shift = crt_rgb_shift();
    return vec3(texture(tex, xy - shift / texture_size.x).r,
                texture(tex, xy).g,
                texture(tex, xy + shift / texture_size.y).b);
}

float crt_noise(vec2 xy) {
    return rand(xy * time) * snow;
}

// GT-only signal response. The CPC palette supplies nominal RGB drive levels.
// The Arnold V compatibility weighting is a reference for the monochrome sum.
float gt_input_signal(vec3 rgb) {
    return dot(rgb, vec3(3.0, 9.0, 1.0) / 13.0);
}

float gt_texel_signal(sampler2D source, ivec2 pixel, vec2 texture_size) {
    vec3 rgb = texelFetch(source, pixel, 0).rgb;
    if (rgb_shift != 0.0) {
        vec2 uv = (vec2(pixel) + 0.5) / texture_size;
        vec2 shift = crt_rgb_shift();
        rgb.r = textureLod(source, uv - shift / texture_size.x, 0.0).r;
        rgb.b = textureLod(source, uv + shift / texture_size.y, 0.0).b;
    }
    return gt_input_signal(rgb);
}

const float GtDriveExponent = 1.5;

float gt_light(float signal, float black_toe) {
    float drive = clamp(signal, 0.0, 1.0);
    // Black cutoff is at zero. Brightness changes the toe while anchoring black and white.
    return pow(drive / mix(black_toe, 1.0, drive), GtDriveExponent);
}

float gt_black_toe() {
    return exp2(-4.0 * clamp(brightness, -0.5, 0.5));
}

vec3 crt_picture(vec3 colour, vec3 white) {
    return clamp((colour - 0.5 * white) * contrast + 0.5 * white + brightness * white, vec3(0.0), white);
}

void crt_output(vec3 colour, vec2 xy, vec2 face_uv, vec2 texture_size) {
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
