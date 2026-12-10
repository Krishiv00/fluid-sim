#version 430 core

in float v_Speed;

out vec4 FragColor;

void main() {
    const vec2 coord = gl_PointCoord * 2.0 - 1.0;
    const float sqrDist = dot(coord, coord);

    if (sqrDist >= 1.0)
        discard;

    const float f = 1.0 - sqrDist;
    const float weight = f * f * f;

    FragColor = vec4(weight, weight * v_Speed, 0.0, 0.0);
}
