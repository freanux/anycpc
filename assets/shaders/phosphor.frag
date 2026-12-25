#version 330

uniform sampler2D tex;
uniform sampler2D previous;
uniform int monitor_type;
uniform float rgb_shift;

layout(location = 0) out vec4 fragment_color;

vec3 to_linear(vec3 encoded) {
    return mix(encoded / 12.92, pow((encoded + 0.055) / 1.055, vec3(2.4)),
               greaterThan(encoded, vec3(0.04045)));
}

vec3 to_display(vec3 linear) {
    return mix(linear * 12.92, 1.055 * pow(linear, vec3(1.0 / 2.4)) - 0.055,
               greaterThan(linear, vec3(0.0031308)));
}

vec3 excitation(sampler2D source, ivec2 pixel) {
    vec3 colour = texelFetch(source, pixel, 0).rgb;
    if (monitor_type >= 3) return colour;

    // The existing monochrome conversion receives the shifted RGB signal.
    vec2 size = vec2(textureSize(source, 0));
    vec2 uv = gl_FragCoord.xy / size;
    vec2 shift = vec2(-0.5) * rgb_shift;
    colour.r = textureLod(source, uv - shift / size.x, 0.0).r;
    colour.b = textureLod(source, uv + shift / size.y, 0.0).b;
    float scale = dot(colour, vec3(0.2126, 0.7152, 0.0722));
    if (monitor_type == 0) return vec3(0.0, scale, 0.0);
    if (monitor_type == 1) return vec3(scale);
    return vec3(scale, scale * 0.75, 0.0);
}

void main() {
    // The offscreen texture uses the same row order as the CPC upload.
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 current = excitation(tex, pixel);
    vec3 last = excitation(previous, pixel);
    vec3 mixed = current;
    if (any(notEqual(current, last))) {
        mixed = to_display(mix(to_linear(current), to_linear(last), 0.5));
    }
    // Store encoded values so that the spatial CRT pass uses its usual filtering.
    fragment_color = vec4(mixed, 1.0);
}
