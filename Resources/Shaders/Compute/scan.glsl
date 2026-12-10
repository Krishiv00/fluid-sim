#version 430 core

// exclusive prefix sum over the cell counts, in three passes:
//   0 - scans every block of 256 cells on its own and writes down the block totals
//   1 - scans the block totals (a single work group, so up to 256 blocks)
//   2 - adds the start of every block to its cells

layout (local_size_x = 256) in;

layout (std430, binding = 6) buffer Cells {
    uint cellStart[];
};

layout (std430, binding = 7) buffer BlockSums {
    uint blockSums[];
};

uniform uint u_Pass;

shared uint s_Values[gl_WorkGroupSize.x];

// returns the sum of the values of all the threads before this one
uint exclusiveScan(uint value) {
    const uint thread = gl_LocalInvocationID.x;

    s_Values[thread] = value;
    memoryBarrierShared();
    barrier();

    for (uint offset = 1u; offset < gl_WorkGroupSize.x; offset <<= 1u) {
        const uint previous = thread >= offset ? s_Values[thread - offset] : 0u;
        barrier();

        s_Values[thread] += previous;
        memoryBarrierShared();
        barrier();
    }

    return s_Values[thread] - value;
}

void main() {
    const uint thread = gl_LocalInvocationID.x;
    const uint block = gl_WorkGroupID.x;
    const uint cell = gl_GlobalInvocationID.x;

    if (u_Pass == 0u) {
        const uint count = cellStart[cell];
        const uint start = exclusiveScan(count);
        cellStart[cell] = start;

        if (thread == gl_WorkGroupSize.x - 1u) blockSums[block] = start + count;
    } else if (u_Pass == 1u) {
        const bool used = thread < blockSums.length();
        const uint start = exclusiveScan(used ? blockSums[thread] : 0u);

        if (used) blockSums[thread] = start;
    } else {
        cellStart[cell] += blockSums[block];
    }
}
