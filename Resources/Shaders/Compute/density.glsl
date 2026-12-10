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

// x - density, y - near density
layout (std430, binding = 3) writeonly buffer Densities {
    vec2 densities[];
};

layout (std430, binding = 4) readonly buffer SpatialIndices {
    SpatialEntry spatialIndices[];
};

layout (std430, binding = 5) readonly buffer SpatialOffsets {
    uint spatialOffsets[];
};

uniform uint u_Count;

uniform float u_SmoothingRadius;

const float PI = 3.14159265358979323846;

float Smoothing(float radius, float dist) {
    if (dist >= radius) return 0.0;

    const float volume = (PI * pow(radius, 4.0)) / 6.0;
    return (radius - dist) * (radius - dist) / volume;
}

float NearSmoothing(float radius, float dist) {
    if (dist >= radius) return 0.0;

    const float scale = 10.0 / (PI * pow(radius, 5.0));
    return (radius - dist) * (radius - dist) * (radius - dist) * scale;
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

// loop over neighbouring particles and accumulate
// their influence (if any) towards this particle's density (x) and near density (y)
void main() {
    const uint idx = gl_GlobalInvocationID.x;
    if (idx >= u_Count) return;

    const vec2 samplePosition = predictedPositions[idx];
    const ivec2 origin = GetCell(samplePosition, u_SmoothingRadius);

    float density = 0.0;
    float nearDensity = 0.0;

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

                const float dist = length(predictedPositions[entry.index] - samplePosition);
                density += Smoothing(u_SmoothingRadius, dist);
                nearDensity += NearSmoothing(u_SmoothingRadius, dist);
            }
        }
    }

    densities[idx] = vec2(density, nearDensity);
}
