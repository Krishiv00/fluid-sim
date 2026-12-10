#version 430 core

// copies the particles into cell order, so neighbours are next to each other in memory

layout (local_size_x = 64) in;

layout (std430, binding = 0) readonly buffer Positions {
    vec2 positions[];
};

layout (std430, binding = 1) readonly buffer Velocities {
    vec2 velocities[];
};

// xy - position, zw - velocity
layout (std430, binding = 2) writeonly buffer SortedParticles {
    vec4 sortedParticles[];
};

layout (std430, binding = 3) writeonly buffer PredictedPositions {
    vec2 predictedPositions[];
};

layout (std430, binding = 5) readonly buffer ParticleCells {
    uvec2 particleCells[];
};

layout (std430, binding = 6) readonly buffer Cells {
    uint cellStart[];
};

uniform uint u_Count;
uniform float u_PredictionFactor;

void main() {
    const uint i = gl_GlobalInvocationID.x;
    if (i >= u_Count) return;

    const uvec2 cell = particleCells[i];
    const uint target = cellStart[cell.x] + cell.y;

    const vec2 position = positions[i];
    const vec2 velocity = velocities[i];

    sortedParticles[target] = vec4(position, velocity);
    predictedPositions[target] = position + velocity * u_PredictionFactor;
}
