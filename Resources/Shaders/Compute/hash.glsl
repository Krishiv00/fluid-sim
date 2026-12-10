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

layout (std430, binding = 4) writeonly buffer SpatialIndices {
    SpatialEntry spatialIndices[];
};

layout (std430, binding = 5) writeonly buffer SpatialOffsets {
    uint spatialOffsets[];
};

uniform uint u_Count;

uniform float u_SmoothingRadius;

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
    const uint i = gl_GlobalInvocationID.x;

    if (i >= spatialIndices.length()) return;

    if (i >= u_Count) {
        spatialIndices[i] = SpatialEntry(i, 0xFFFFFFFFu, 0xFFFFFFFFu);
        return;
    }

    const ivec2 cell = GetCell(predictedPositions[i], u_SmoothingRadius);
    const uint hash = HashCell(cell);
    spatialIndices[i] = SpatialEntry(i, hash, KeyFromHash(hash, u_Count));

    spatialOffsets[i] = u_Count;
}
