#version 430 core

layout (local_size_x = 64) in;

layout (std430, binding = 3) readonly buffer PredictedPositions {
    vec2 predictedPositions[];
};

// x - density, y - near density
layout (std430, binding = 4) writeonly buffer Densities {
    vec2 densities[];
};

layout (std430, binding = 6) readonly buffer Cells {
    uint cellStart[];
};

uniform uint u_Count;
uniform float u_SmoothingRadius;
uniform ivec2 u_GridSize;
uniform float u_CellSize;
uniform int u_Reach; // how many cells away a neighbour can be

const float PI = 3.14159265358979323846;

// loop over neighbouring particles and accumulate
// their influence (if any) towards this particle's density (x) and near density (y)
void main() {
    const uint idx = gl_GlobalInvocationID.x;
    if (idx >= u_Count) return;

    const float radius = u_SmoothingRadius;
    const float sqrRadius = radius * radius;

    const vec2 samplePosition = predictedPositions[idx];
    const ivec2 origin = clamp(ivec2(floor(samplePosition / u_CellSize)), ivec2(0), u_GridSize - 1);

    const int minX = max(origin.x - u_Reach, 0);
    const int maxX = min(origin.x + u_Reach, u_GridSize.x - 1);
    const int maxY = min(origin.y + u_Reach, u_GridSize.y - 1);

    float density = 0.0;
    float nearDensity = 0.0;

    for (int y = max(origin.y - u_Reach, 0); y <= maxY; ++y) {
        const int row = y * u_GridSize.x;
        const uint end = cellStart[row + maxX + 1];

        for (uint i = cellStart[row + minX]; i < end; ++i) {
            const vec2 delta = predictedPositions[i] - samplePosition;
            const float sqrDist = dot(delta, delta);
            if (sqrDist >= sqrRadius) continue;

            const float value = radius - sqrt(sqrDist);
            density += value * value;
            nearDensity += value * value * value;
        }
    }

    const float radius4 = sqrRadius * sqrRadius;
    densities[idx] = vec2(
        density * (6.0 / (PI * radius4)),
        nearDensity * (10.0 / (PI * radius4 * radius))
    );
}
