#version 430 core

// external forces, position prediction, and counting how many particles land in every grid cell

layout (local_size_x = 64) in;

layout (std430, binding = 0) readonly buffer Positions {
    vec2 positions[];
};

layout (std430, binding = 1) buffer Velocities {
    vec2 velocities[];
};

// x - cell of the particle, y - its slot inside that cell
layout (std430, binding = 5) writeonly buffer ParticleCells {
    uvec2 particleCells[];
};

// holds the particle count of every cell here, scan.glsl turns it into the start of every cell
layout (std430, binding = 6) buffer Cells {
    uint cellStart[];
};

uniform uint u_Count;
uniform float u_DeltaTime;

uniform float u_Gravity;
uniform float u_PredictionFactor;
uniform float u_CellSize;
uniform float u_InteractionRadius;

uniform vec2 u_InteractionPoint;
uniform float u_InteractionStrength;

uniform ivec2 u_GridSize;

// gravity, plus the mouse pulling (strength > 0) or pushing (strength < 0) particles
vec2 externalForces(vec2 position, vec2 velocity) {
    const vec2 gravity = vec2(0.0, u_Gravity);

    if (u_InteractionStrength == 0.0) return gravity;

    const vec2 offset = u_InteractionPoint - position;
    const float sqrDist = dot(offset, offset);
    if (sqrDist >= u_InteractionRadius * u_InteractionRadius) return gravity;

    const float dist = sqrt(sqrDist);
    const float centreT = 1.0 - dist / u_InteractionRadius;
    const vec2 dirToCentre = dist > 0.0 ? offset / dist : vec2(0.0, 0.0);

    // pulling cancels gravity near the centre so particles can be lifted, pushing keeps it
    const float pull = clamp(u_InteractionStrength / 10.0, 0.0, 1.0);
    const float gravityWeight = 1.0 - centreT * pull;

    vec2 acceleration = gravity * gravityWeight + dirToCentre * (centreT * u_InteractionStrength);
    acceleration += velocity * -centreT;

    return acceleration;
}

void main() {
    const uint i = gl_GlobalInvocationID.x;
    if (i >= u_Count) return;

    const vec2 position = positions[i];
    vec2 velocity = velocities[i];

    velocity += externalForces(position, velocity) * u_DeltaTime;
    velocities[i] = velocity;

    const vec2 predicted = position + velocity * u_PredictionFactor;

    // clamping keeps neighbours in neighbouring cells, so out of bounds predictions are fine
    const ivec2 cell = clamp(ivec2(floor(predicted / u_CellSize)), ivec2(0), u_GridSize - 1);
    const uint index = uint(cell.y * u_GridSize.x + cell.x);

    particleCells[i] = uvec2(index, atomicAdd(cellStart[index], 1u));
}
