uniform sampler2D previous;
uniform bool monochrome;

vec3 excitation(sampler2D source, ivec2 pixel) {
    if (!monochrome) return texelFetch(source, pixel, 0).rgb;
    float signal = gt_texel_signal(source, pixel, vec2(textureSize(source, 0)));
    return vec3(gt_light(signal, gt_black_toe()), 0.0, 0.0);
}

void main() {
    // The offscreen texture uses the same row order as the CPC upload.
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 current = excitation(tex, pixel);
    vec3 last = excitation(previous, pixel);
    vec3 mixed = current;
    if (monochrome) {
        // GT history stores scalar linear light in R. CTM retains encoded RGB history.
        mixed.r = mix(current.r, last.r, 0.5);
    } else if (any(notEqual(current, last))) {
        mixed = to_display(mix(to_linear(current), to_linear(last), 0.5));
    }
    fragment_color = vec4(mixed, 1.0);
}
