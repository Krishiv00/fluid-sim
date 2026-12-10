#version 430 core

layout (local_size_x = 256) in;

struct SpatialEntry {
    uint index;
    uint hash;
    uint key;
};

layout (std430, binding = 4) buffer SpatialIndices {
    SpatialEntry spatialIndices[];
};

uniform uint u_K;
uniform uint u_J;

void main() {
    const uint thread = gl_GlobalInvocationID.x;

    const uint low = thread & (u_J - 1u);
    const uint left = ((thread - low) << 1u) | low;
    const uint right = left | u_J;

    if (right >= spatialIndices.length()) return;

    const bool ascending = (left & u_K) == 0u;

    const SpatialEntry a = spatialIndices[left];
    const SpatialEntry b = spatialIndices[right];

    if (ascending ? a.key > b.key : a.key < b.key) {
        spatialIndices[left] = b;
        spatialIndices[right] = a;
    }
}
