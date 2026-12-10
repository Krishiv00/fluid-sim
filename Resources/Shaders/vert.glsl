#version 430 core

layout (location = 0) in vec2 a_Position;

layout (std430, binding = 1) readonly buffer Velocities {
    vec2 velocities[];
};

uniform mat4 u_Camera;
uniform float u_Radius;
uniform float u_VelocityMax;

out vec3 v_Colour;

const int KeyCount = 4;
const vec3 KeyColours[KeyCount] = vec3[](
    vec3(0.13363299, 0.34235913, 0.7264151),  // blue
    vec3(0.2980392,  1.0,        0.56327766), // green
    vec3(1.0,        0.9309917,  0.0),        // yellow
    vec3(0.96862745, 0.28555763, 0.031372573) // orange
);
const float KeyTimes[KeyCount] = float[](
    4064.0 / 65535.0,
    33191.0 / 65535.0,
    46738.0 / 65535.0,
    1.0
);

vec3 toLinear(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec3 toGamma(vec3 c) {
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

vec3 evaluateGradient(float t) {
    if (t <= KeyTimes[0]) return KeyColours[0];

    for (int i = 1; i < KeyCount; ++i) {
        if (t <= KeyTimes[i]) {
            const float f = (t - KeyTimes[i - 1]) / (KeyTimes[i] - KeyTimes[i - 1]);
            return toGamma(mix(toLinear(KeyColours[i - 1]), toLinear(KeyColours[i]), f));
        }
    }

    return KeyColours[KeyCount - 1];
}

void main() {
    gl_Position = u_Camera * vec4(a_Position, 0.0, 1.0);
    gl_PointSize = u_Radius * 2.0;

    const float speed = length(velocities[gl_VertexID]);
    v_Colour = evaluateGradient(clamp(speed / u_VelocityMax, 0.0, 1.0));
}
