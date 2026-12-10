#version 430 core

layout (local_size_x = 64) in;

struct SpatialEntry {
    uint index;
    uint hash;
    uint key;
};

layout (std430, binding = 1) readonly buffer PredictedPositions {
    vec2 predictedPositions[];
};

layout (std430, binding = 2) readonly buffer Velocities {
    vec2 velocities[];
};

layout (std430, binding = 4) readonly buffer SpatialIndices {
    SpatialEntry spatialIndices[];
};

layout (std430, binding = 5) readonly buffer SpatialOffsets {
    uint spatialOffsets[];
};

layout (std430, binding = 6) writeonly buffer Viscosities {
    vec2 viscosities[];
};

uniform uint u_Count;

uniform float u_SmoothingRadius;

const float PI = 3.14159265358979323846;

float ViscositySmoothing(float radius, float dist) {
    if (dist >= radius) return 0.0;

    const float scale = 4.0 / (PI * pow(radius, 8.0));
    const float value = radius * radius - dist * dist;
    return value * value * value * scale;
}

const uint HashK1 = 15823u;
const uint HashK2 = 9737333u;

ivec2 GetCell(vec2 position, float radius) {
    return ivec2(floor(position / radius));
}

uint HashCell(ivec2 cell) {
    return uint(cell.x) * HashK1 + uint(cell.y) * HashK2;
}

uint KeyFromHash(uint hash, uint tableSize) {
    return hash % tableSize;
}

void main() {
    const uint idx = gl_GlobalInvocationID.x;
    if (idx >= u_Count) return;

    const vec2 samplePosition = predictedPositions[idx];
    const vec2 sampleVelocity = velocities[idx];

    const ivec2 origin = GetCell(samplePosition, u_SmoothingRadius);

    vec2 viscosity = vec2(0.0, 0.0);

    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            const uint hash = HashCell(ivec2(origin.x + dx, origin.y + dy));
            const uint key = KeyFromHash(hash, u_Count);

            uint current = spatialOffsets[key];

            while (current < u_Count) {
                const SpatialEntry entry = spatialIndices[current++];

                // no longer looking at the correct bin
                if (entry.key != key) break;
                // different cell that landed in the same bin
                if (entry.hash != hash) continue;

                const uint i = entry.index;
                if (i == idx) continue;

                const float dist = length(predictedPositions[i] - samplePosition);
                if (dist >= u_SmoothingRadius) continue;

                viscosity += (velocities[i] - sampleVelocity) * ViscositySmoothing(u_SmoothingRadius, dist);
            }
        }
    }

    viscosities[idx] = viscosity;
}
