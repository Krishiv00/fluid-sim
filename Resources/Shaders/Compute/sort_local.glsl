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

const uint BlockSize = gl_WorkGroupSize.x * 2u;

shared SpatialEntry s_Entries[BlockSize];

void sync() {
    memoryBarrierShared();
    barrier();
}

void main() {
    const uint thread = gl_LocalInvocationID.x;
    const uint block = gl_WorkGroupID.x * BlockSize;

    s_Entries[thread] = spatialIndices[block + thread];
    s_Entries[thread + gl_WorkGroupSize.x] = spatialIndices[block + thread + gl_WorkGroupSize.x];
    sync();

    for (uint k = 2u; k <= BlockSize; k <<= 1u) {
        for (uint j = k >> 1u; j > 0u; j >>= 1u) {
            const uint low = thread & (j - 1u);
            const uint left = ((thread - low) << 1u) | low;
            const uint right = left | j;

            const bool ascending = ((block + left) & k) == 0u;

            const SpatialEntry a = s_Entries[left];
            const SpatialEntry b = s_Entries[right];

            if (ascending ? a.key > b.key : a.key < b.key) {
                s_Entries[left] = b;
                s_Entries[right] = a;
            }

            sync();
        }
    }

    spatialIndices[block + thread] = s_Entries[thread];
    spatialIndices[block + thread + gl_WorkGroupSize.x] = s_Entries[thread + gl_WorkGroupSize.x];
}
