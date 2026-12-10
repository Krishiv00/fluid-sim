#version 430 core

layout (local_size_x = 64) in;

struct SpatialEntry {
    uint index;
    uint hash;
    uint key;
};

layout (std430, binding = 4) readonly buffer SpatialIndices {
    SpatialEntry spatialIndices[];
};

layout (std430, binding = 5) writeonly buffer SpatialOffsets {
    uint spatialOffsets[];
};

uniform uint u_Count;

void main() {
    const uint i = gl_GlobalInvocationID.x;
    if (i >= u_Count) return;

    const uint key = spatialIndices[i].key;
    const uint keyPrev = i == 0u ? u_Count : spatialIndices[i - 1u].key;

    if (key != keyPrev) spatialOffsets[key] = i;
}
