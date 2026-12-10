#version 430 core

out vec4 FragColor;

void main() {
    vec2 coord = gl_PointCoord * 2.0 - 1.0;

    if (dot(coord, coord) > 1.0)
        discard;

    FragColor = vec4(0.0, 0.5, 1.0, 1.0);
}