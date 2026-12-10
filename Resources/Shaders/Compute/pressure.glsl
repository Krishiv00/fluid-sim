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

layout (std430, binding = 2) buffer Velocities {
    vec2 velocities[];
};

// x - density, y - near density
layout (std430, binding = 3) readonly buffer Densities {
    vec2 densities[];
};

layout (std430, binding = 4) readonly buffer SpatialIndices {
    SpatialEntry spatialIndices[];
};

layout (std430, binding = 5) readonly buffer SpatialOffsets {
    uint spatialOffsets[];
};

uniform uint u_Count;
uniform float u_DeltaTime;

uniform float u_SmoothingRadius;
uniform float u_RestDensity;
uniform float u_Pressure;
uniform float u_NearPressure;

const float PI = 3.14159265358979323846;

float SmoothingSlope(float radius, float dist) {
    if (dist >= radius) return 0.0;

    const float scale = 12.0 / (pow(radius, 4.0) * PI);
    return (dist - radius) * scale;
}

float NearSmoothingSlope(float radius, float dist) {
    if (dist >= radius) return 0.0;

    const float scale = 30.0 / (pow(radius, 5.0) * PI);
    return -(radius - dist) * (radius - dist) * scale;
}

float GetPreassure(float density) {
    return (density - u_RestDensity) * u_Pressure;
}

float GetNearPreassure(float nearDensity) {
    return nearDensity * u_NearPressure;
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

// applying preassure force
void main() {
    const uint idx = gl_GlobalInvocationID.x;
    if (idx >= u_Count) return;

    const vec2 samplePosition = predictedPositions[idx];
    const float samplePreassure = GetPreassure(densities[idx].x);
    const float sampleNearPreassure = GetNearPreassure(densities[idx].y);

    const ivec2 origin = GetCell(samplePosition, u_SmoothingRadius);

    vec2 preassure = vec2(0.0, 0.0);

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

                const vec2 delta = predictedPositions[i] - samplePosition;
                const float dist = length(delta);
                if (dist >= u_SmoothingRadius) continue;

                const vec2 dir = dist > 0.0 ? delta / dist : vec2(0.0, 1.0);

                const float density = densities[i].x;
                const float nearDensity = densities[i].y;

                const float sharedPreassure = 0.5 * (GetPreassure(density) + samplePreassure);
                const float sharedNearPreassure = 0.5 * (GetNearPreassure(nearDensity) + sampleNearPreassure);

                preassure += sharedPreassure * dir * SmoothingSlope(u_SmoothingRadius, dist) / density;
                preassure += sharedNearPreassure * dir * NearSmoothingSlope(u_SmoothingRadius, dist) / nearDensity;
            }
        }
    }

    const vec2 acceleration = preassure / densities[idx].x;
    velocities[idx] += acceleration * u_DeltaTime;
}
