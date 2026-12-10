#version 430 core

in vec3 v_Colour;

out vec4 FragColor;

void main() {
    vec2 coord = gl_PointCoord * 2.0 - 1.0;

    if (dot(coord, coord) > 1.0)
        discard;

    FragColor = vec4(v_Colour, 1.0);
}
