#version 430 core

layout (location = 0) in vec2 a_Position;

uniform mat4 u_Camera;
uniform float u_Radius;

void main() {
    gl_Position = u_Camera * vec4(a_Position, 0.0, 1.0);
    gl_PointSize = u_Radius * 2.0;
}