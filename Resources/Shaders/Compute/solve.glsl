#version 430 core

// pressure, viscosity, movement and collisions, all from a single neighbour search
// it only reads the sorted copies, so writing the results straight to the particles is safe

layout (local_size_x = 64) in;

layout (std430, binding = 0) writeonly buffer Positions {
    vec2 positions[];
};

layout (std430, binding = 1) writeonly buffer Velocities {
    vec2 velocities[];
};

// xy - position, zw - velocity
layout (std430, binding = 2) readonly buffer SortedParticles {
    vec4 sortedParticles[];
};

layout (std430, binding = 3) readonly buffer PredictedPositions {
    vec2 predictedPositions[];
};

// x - density, y - near density
layout (std430, binding = 4) readonly buffer Densities {
    vec2 densities[];
};

layout (std430, binding = 6) readonly buffer Cells {
    uint cellStart[];
};

uniform uint u_Count;
uniform float u_DeltaTime;

uniform float u_SmoothingRadius;
uniform float u_RestDensity;
uniform float u_Pressure;
uniform float u_NearPressure;
uniform float u_Viscosity;
uniform float u_Damping;

uniform vec2 u_Viewport;
uniform ivec2 u_GridSize;
uniform float u_CellSize;
uniform int u_Reach; // how many cells away a neighbour can be

const float PI = 3.14159265358979323846;

void boxCollisions(inout vec2 position, inout vec2 velocity) {
    // left - right
    if (position.x < 0.0) {
        position.x = 0.0;
        velocity.x *= -u_Damping;
    } else if (position.x > u_Viewport.x) {
        position.x = u_Viewport.x;
        velocity.x *= -u_Damping;
    }

    // top - bottom
    if (position.y < 0.0) {
        position.y = 0.0;
        velocity.y *= -u_Damping;
    } else if (position.y > u_Viewport.y) {
        position.y = u_Viewport.y;
        velocity.y *= -u_Damping;
    }
}

void main() {
    const uint idx = gl_GlobalInvocationID.x;
    if (idx >= u_Count) return;

    const float radius = u_SmoothingRadius;
    const float sqrRadius = radius * radius;

    const vec4 particle = sortedParticles[idx];
    const vec2 sampleVelocity = particle.zw;

    const vec2 samplePosition = predictedPositions[idx];
    const vec2 sampleDensity = densities[idx];
    const float samplePressure = (sampleDensity.x - u_RestDensity) * u_Pressure;
    const float sampleNearPressure = sampleDensity.y * u_NearPressure;

    const ivec2 origin = clamp(ivec2(floor(samplePosition / u_CellSize)), ivec2(0), u_GridSize - 1);

    const int minX = max(origin.x - u_Reach, 0);
    const int maxX = min(origin.x + u_Reach, u_GridSize.x - 1);
    const int maxY = min(origin.y + u_Reach, u_GridSize.y - 1);

    vec2 pressure = vec2(0.0);
    vec2 nearPressure = vec2(0.0);
    vec2 viscosity = vec2(0.0);

    for (int y = max(origin.y - u_Reach, 0); y <= maxY; ++y) {
        const int row = y * u_GridSize.x;
        const uint end = cellStart[row + maxX + 1];

        for (uint i = cellStart[row + minX]; i < end; ++i) {
            if (i == idx) continue;

            const vec2 delta = predictedPositions[i] - samplePosition;
            const float sqrDist = dot(delta, delta);
            if (sqrDist >= sqrRadius) continue;

            const float dist = sqrt(sqrDist);
            const vec2 dir = dist > 0.0 ? delta / dist : vec2(0.0, 1.0);
            const float value = radius - dist;

            const vec2 density = densities[i];
            const float sharedPressure = 0.5 * ((density.x - u_RestDensity) * u_Pressure + samplePressure);
            const float sharedNearPressure = 0.5 * (density.y * u_NearPressure + sampleNearPressure);

            pressure -= dir * (sharedPressure * value / density.x);
            nearPressure -= dir * (sharedNearPressure * value * value / density.y);

            const float falloff = sqrRadius - sqrDist;
            viscosity += (sortedParticles[i].zw - sampleVelocity) * (falloff * falloff * falloff);
        }
    }

    // the constant part of the kernels only has to be applied once
    const float radius4 = sqrRadius * sqrRadius;
    const float slopeScale = 12.0 / (PI * radius4);
    const float nearSlopeScale = 30.0 / (PI * radius4 * radius);
    const float viscosityScale = 4.0 / (PI * radius4 * radius4);

    const vec2 pressureAcceleration = (pressure * slopeScale + nearPressure * nearSlopeScale) / sampleDensity.x;
    const vec2 viscosityAcceleration = viscosity * (viscosityScale * u_Viscosity);

    vec2 velocity = sampleVelocity + (pressureAcceleration + viscosityAcceleration) * u_DeltaTime;
    vec2 position = particle.xy + velocity * u_DeltaTime;
    boxCollisions(position, velocity);

    positions[idx] = position;
    velocities[idx] = velocity;
}
