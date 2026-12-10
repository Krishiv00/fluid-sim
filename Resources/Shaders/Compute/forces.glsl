#version 430 core

layout (local_size_x = 64) in;

layout (std430, binding = 0) readonly buffer Positions {
    vec2 positions[];
};

layout (std430, binding = 1) writeonly buffer PredictedPositions {
    vec2 predictedPositions[];
};

layout (std430, binding = 2) buffer Velocities {
    vec2 velocities[];
};

uniform uint u_Count;
uniform float u_DeltaTime;

uniform float u_Gravity;
uniform float u_PredictionFactor;
uniform float u_InteractionRadius;

uniform vec2 u_InteractionPoint;
uniform float u_InteractionStrength;

// gravity, plus the mouse pulling (strength > 0) or pushing (strength < 0) particles
vec2 externalForces(vec2 position, vec2 velocity) {
    const vec2 gravity = vec2(0.0, u_Gravity);

    if (u_InteractionStrength == 0.0) return gravity;

    const vec2 offset = u_InteractionPoint - position;
    const float sqrDist = dot(offset, offset);
    if (sqrDist >= u_InteractionRadius * u_InteractionRadius) return gravity;

    const float dist = sqrt(sqrDist);
    const float centreT = 1.0 - dist / u_InteractionRadius;
    const vec2 dirToCentre = dist > 0.0 ? offset / dist : vec2(0.0, 0.0);

    const float pull = clamp(u_InteractionStrength / 10.0, 0.0, 1.0);
    const float gravityWeight = 1.0 - centreT * pull;

    vec2 acceleration = gravity * gravityWeight + dirToCentre * (centreT * u_InteractionStrength);
    acceleration += velocity * -centreT;

    return acceleration;
}

void main() {
    const uint i = gl_GlobalInvocationID.x;
    if (i >= u_Count) return;

    velocities[i] += externalForces(positions[i], velocities[i]) * u_DeltaTime;
    predictedPositions[i] = positions[i] + velocities[i] * u_PredictionFactor;
}
