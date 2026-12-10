#version 430 core

layout (location = 0) in vec2 a_Position;

layout (std430, binding = 1) readonly buffer Velocities {
    vec2 velocities[];
};

uniform mat4 u_Camera;
uniform float u_Radius;
uniform float u_VelocityMax;

out float v_Speed;

void main() {
    gl_Position = u_Camera * vec4(a_Position, 0.0, 1.0);
    gl_PointSize = u_Radius * 2.0;

    v_Speed = clamp(length(velocities[gl_VertexID]) / u_VelocityMax, 0.0, 1.0);
}
