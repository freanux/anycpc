#version 330

uniform sampler2D tex;
uniform bool use_phosphor;
uniform float time;
uniform int monitor_type;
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

float stripe(float coordinate, float dark_value) {
    float wave = sin(2.0 * Pi * coordinate);
    float antialias_width = max(fwidth(coordinate) * 2.0 * Pi, 0.0001);
    float pattern = smoothstep(-antialias_width, antialias_width, wave);
    return mix(1.0, dark_value, pattern);
}

bool outside_texture(vec2 uv) {
    return uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0;
}

void main() {
    vec2 texture_size = textureSize(tex, 0);
	float ty = time * 1.0;
	float yt = tex_coord.y - ty;
	float offset = snoise(vec2(yt * 3.0, 0.0)) * 0.2;
	//offset = pow(offset * long_wave_distortion, 3.0) / long_wave_distortion;
    offset = offset * offset * offset * long_wave_distortion * long_wave_distortion;
	offset += snoise(vec2(yt * 50.0, 0.0)) * short_wave_distortion * 0.001;
	vec2 xy = vec2(fract(tex_coord.x + offset), tex_coord.y);  

    xy = mix(xy, curve(xy), curvature);

    if (outside_texture(xy)) {
        fragment_color = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

	vec4 col;
	if (use_phosphor && monitor_type < 3) {
		// Monochrome excitation was shifted and tinted in the integration pass.
		col = texture(tex, xy);
		float noise = rand(xy * time) * snow;
		if (monitor_type == 0) col.g += noise;
		else if (monitor_type == 1) col.rgb += vec3(noise);
		else col.rg += vec2(noise, noise * 0.75);
	} else {
		// RGB shift
		vec2 shift = vec2(-0.5) * rgb_shift;
		vec4 c1 = texture(tex, xy - shift / texture_size.x);
		vec4 c2 = texture(tex, xy);
		vec4 c3 = texture(tex, xy + shift / texture_size.y);
		col = vec4(c1.r, c2.g, c3.b, 1.0);

		// add snow
		col.rgb += vec3(rand(xy * time) * snow);
	}

	// monitor
	//    scale = (col.g * 9.0 + col.r * 3.0 + col.b) / 13.0;
	// or scale = dot(col.rgb, vec3(0.231, 0.692, 0.077))
	// the gamma corrected values are used below
	if (!use_phosphor && monitor_type == 0) {
        // green monitor
		float scale = dot(col.rgb, vec3(0.2126, 0.7152, 0.0722));
		col.rgb = vec3(0.0, scale, 0.0);
	} else if (!use_phosphor && monitor_type == 1) {
        // grayscale monitor
		float scale = dot(col.rgb, vec3(0.2126, 0.7152, 0.0722));
		col.rgb = vec3(scale, scale, scale);
    } else if (!use_phosphor && monitor_type == 2) {
        // amber monitor
		float scale = dot(col.rgb, vec3(0.2126, 0.7152, 0.0722));
		col.rgb = vec3(scale, scale * 0.75, 0.0);
    } else if (monitor_type >= 3) {
        // vert scanlines (on colour monitor only)
        col.rgb *= stripe(xy.x * texture_size.x * 0.5, scanline_intensity);
    }

    // horz scanlines
    col.rgb *= stripe(xy.y * texture_size.y, scanline_intensity * 0.35);
    
    // brightness and contrast
    col.rgb = (col.rgb - 0.5) * contrast + 0.5 + brightness;

    // debugger beam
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
        col.rgb = mix(col.rgb, vec3(0.9), beam);
    }

    // output
	fragment_color = vec4(col.rgb * corner(xy), 1.0);
}
