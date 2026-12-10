#version 430 core

layout (local_size_x = 64) in;

layout (std430, binding = 0) buffer Positions {
    vec2 positions[];
};

layout (std430, binding = 2) buffer Velocities {
    vec2 velocities[];
};

layout (std430, binding = 6) readonly buffer Viscosities {
    vec2 viscosities[];
};

uniform uint u_Count;
uniform float u_DeltaTime;

uniform float u_Damping;
uniform float u_Viscosity;

uniform vec2 u_Viewport;

void boxCollisions(inout vec2 position, inout vec2 velocity) {
    const float minX = 0.0;
    const float maxX = u_Viewport.x;

    // left - right
    if (position.x < minX) {
        position.x = minX;
        velocity.x *= -u_Damping;
    } else if (position.x > maxX) {
        position.x = maxX;
        velocity.x *= -u_Damping;
    }

    const float minY = 0.0;
    const float maxY = u_Viewport.y;

    // top - bottom
    if (position.y < minY) {
        position.y = minY;
        velocity.y *= -u_Damping;
    } else if (position.y > maxY) {
        position.y = maxY;
        velocity.y *= -u_Damping;
    }
}

// applying viscosity, movement and handling collisions
void main() {
    const uint i = gl_GlobalInvocationID.x;
    if (i >= u_Count) return;

    vec2 position = positions[i];
    vec2 velocity = velocities[i];

    velocity += viscosities[i] * u_Viscosity * u_DeltaTime;

    position += velocity * u_DeltaTime;
    boxCollisions(position, velocity);

    positions[i] = position;
    velocities[i] = velocity;
}
