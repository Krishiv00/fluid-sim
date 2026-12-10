#version 430 core

in vec2 v_UV;

out vec4 FragColor;

uniform vec2 u_Resolution;
uniform float u_TileSize;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    const vec2 p = v_UV * u_Resolution / u_TileSize;
    const vec2 cell = floor(p);
    const vec2 local = abs(fract(p) - 0.5);

    const float edge = 0.5 - max(local.x, local.y);
    const float grout = 1.0 - smoothstep(0.0, 0.025, edge);

    vec3 colour = mix(vec3(0.025, 0.05, 0.085), vec3(0.075, 0.13, 0.2), v_UV.y);
    colour *= 0.88 + 0.24 * hash(cell);
    colour = mix(colour, colour * 0.45, grout);

    // soft light from the top left
    colour += vec3(0.1, 0.16, 0.2) * pow(max(1.0 - length((v_UV - vec2(0.25, 1.0)) * vec2(1.0, 1.6)), 0.0), 2.0);

    // vignette
    const vec2 centre = v_UV - 0.5;
    colour *= 1.0 - dot(centre, centre) * 0.8;

    // noise so the dark gradient does not band in 8 bits
    colour += (hash(gl_FragCoord.xy) - 0.5) / 255.0;

    FragColor = vec4(colour, 1.0);
}
