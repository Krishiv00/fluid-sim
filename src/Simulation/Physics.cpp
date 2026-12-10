#include <algorithm>
#include <cmath>
#include <numbers>

#include "Simulation.hpp"

using namespace sim;

[[nodiscard]]
static constexpr float Smoothing(float radius, float dist) {
    if (dist >= radius) return 0.f;

    const float volume = (std::numbers::pi * std::powf(radius, 4.f)) / 6.f;
    return (radius - dist) * (radius - dist) / volume;
}

[[nodiscard]]
static constexpr float SmoothingSlope(float radius, float dist) {
    if (dist >= radius) return 0.f;

    const float scale = 12.f / (std::powf(radius, 4.f) * std::numbers::pi);
    return (dist - radius) * scale;
}

[[nodiscard]]
static constexpr float NearSmoothing(float radius, float dist) {
    if (dist >= radius) return 0.f;

    const float scale = 10.f / (std::numbers::pi * std::powf(radius, 5.f));
    return (radius - dist) * (radius - dist) * (radius - dist) * scale;
}

[[nodiscard]]
static constexpr float NearSmoothingSlope(float radius, float dist) {
    if (dist >= radius) return 0.f;

    const float scale = 30.f / (std::powf(radius, 5.f) * std::numbers::pi);
    return -(radius - dist) * (radius - dist) * scale;
}

[[nodiscard]]
static constexpr float ViscositySmoothing(float radius, float dist) {
    if (dist >= radius) return 0.f;

    const float scale = 4.f / (std::numbers::pi * std::powf(radius, 8.f));
    const float value = radius * radius - dist * dist;
    return value * value * value * scale;
}

[[nodiscard]]
static constexpr float GetPreassure(float density) {
    return (density - RestDensity) * Pressure;
}

[[nodiscard]]
static constexpr float GetNearPreassure(float nearDensity) {
    return nearDensity * NearPressure;
}

#pragma region SpatialHash

static constexpr unsigned int HashK1 = 15823u;
static constexpr unsigned int HashK2 = 9737333u;

[[nodiscard]]
static vec2i GetCell(vec2f position, float radius) {
    return vec2i(
        static_cast<int>(std::floor(position.x / radius)),
        static_cast<int>(std::floor(position.y / radius))
    );
}

[[nodiscard]]
static constexpr unsigned int HashCell(vec2i cell) {
    // negative cells wrap around, same as unsigned math on the gpu
    return static_cast<unsigned int>(cell.x) * HashK1 + static_cast<unsigned int>(cell.y) * HashK2;
}

[[nodiscard]]
static constexpr unsigned int KeyFromHash(unsigned int hash, unsigned int tableSize) {
    return hash % tableSize;
}

void Engine::updateSpatialHash() {
    const unsigned int count = static_cast<unsigned int>(m_Positions.size());

    m_SpatialIndices.resize(count);
    m_SpatialOffsets.assign(count, count);

    for (unsigned int i = 0; i < count; ++i) {
        const vec2i cell = GetCell(m_PredictedPositions[i], SmoothingRadius);
        const unsigned int hash = HashCell(cell);
        m_SpatialIndices[i] = {i, hash, KeyFromHash(hash, count)};
    }

    std::sort(m_SpatialIndices.begin(), m_SpatialIndices.end(),
        [](const SpatialEntry& a, const SpatialEntry& b) { return a.key < b.key; });

    // offsets[key] = first entry of that key in the sorted array
    for (unsigned int i = 0; i < count; ++i) {
        const unsigned int key = m_SpatialIndices[i].key;
        const unsigned int keyPrev = i == 0 ? count : m_SpatialIndices[i - 1].key;

        if (key != keyPrev) m_SpatialOffsets[key] = i;
    }
}

template <typename Fn>
void Engine::forEachNeighbour(vec2f point, Fn&& fn) const {
    const unsigned int count = static_cast<unsigned int>(m_Positions.size());
    const vec2i origin = GetCell(point, SmoothingRadius);

    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            const unsigned int hash = HashCell(vec2i(origin.x + dx, origin.y + dy));
            const unsigned int key = KeyFromHash(hash, count);

            unsigned int current = m_SpatialOffsets[key];

            while (current < count) {
                const SpatialEntry& entry = m_SpatialIndices[current++];

                // no longer looking at the correct bin
                if (entry.key != key) break;
                // different cell that landed in the same bin
                if (entry.hash != hash) continue;

                fn(entry.index);
            }
        }
    }
}

#pragma region ExternalForces

vec2f Engine::externalForces(vec2f position, vec2f velocity) const {
    const vec2f gravity(0.f, Gravity);

    if (m_InteractionStrength == 0.f) return gravity;

    const vec2f offset = m_InteractionPoint - position;
    const float sqrDist = offset.x * offset.x + offset.y * offset.y;
    if (sqrDist >= InteractionRadius * InteractionRadius) return gravity;

    const float dist = std::sqrt(sqrDist);
    const float centreT = 1.f - dist / InteractionRadius;
    const vec2f dirToCentre = dist > 0.f ? offset / dist : vec2f(0.f, 0.f);

    // pulling cancels gravity near the centre so particles can be lifted, pushing keeps it
    const float pull = std::clamp(m_InteractionStrength / 10.f, 0.f, 1.f);
    const float gravityWeight = 1.f - centreT * pull;

    vec2f acceleration = gravity * gravityWeight + dirToCentre * (centreT * m_InteractionStrength);
    acceleration += velocity * -centreT;

    return acceleration;
}

#pragma region Density

vec2f Engine::densityFor(std::size_t idx) const {
    const vec2f sample = m_PredictedPositions[idx];

    float density = 0.f;
    float nearDensity = 0.f;

    forEachNeighbour(sample, [&](unsigned int i) {
        const float dist = (m_PredictedPositions[i] - sample).Length();
        density += Smoothing(SmoothingRadius, dist);
        nearDensity += NearSmoothing(SmoothingRadius, dist);
    });

    return vec2f(density, nearDensity);
}

float Engine::DensityAt(vec2f point) const {
    float density = 0.f;

    for (const vec2f position : m_Positions) {
        const float dist = (position - point).Length();
        density += Smoothing(SmoothingRadius, dist);
    }

    return density;
}

#pragma region Pressure

vec2f Engine::preassureFor(std::size_t idx) const {
    const vec2f samplePosition = m_PredictedPositions[idx];
    const float samplePreassure = GetPreassure(m_Densities[idx].x);
    const float sampleNearPreassure = GetNearPreassure(m_Densities[idx].y);

    vec2f preassure(0.f, 0.f);

    forEachNeighbour(samplePosition, [&](unsigned int i) {
        if (i == idx) return;

        const vec2f delta = m_PredictedPositions[i] - samplePosition;
        const float dist = delta.Length();
        if (dist >= SmoothingRadius) return;

        const vec2f dir = dist > 0.f ? delta / dist : vec2f(0.f, 1.f);

        const float density = m_Densities[i].x;
        const float nearDensity = m_Densities[i].y;

        const float shared = 0.5f * (GetPreassure(density) + samplePreassure);
        const float nearShared = 0.5f * (GetNearPreassure(nearDensity) + sampleNearPreassure);

        preassure += shared * dir * SmoothingSlope(SmoothingRadius, dist) / density;
        preassure += nearShared * dir * NearSmoothingSlope(SmoothingRadius, dist) / nearDensity;
    });

    return preassure;
}

#pragma region Viscosity

vec2f Engine::viscosityFor(std::size_t idx) const {
    const vec2f samplePosition = m_PredictedPositions[idx];
    const vec2f sampleVelocity = m_Velocities[idx];

    vec2f viscosity(0.f, 0.f);

    forEachNeighbour(samplePosition, [&](unsigned int i) {
        if (i == idx) return;

        const float dist = (m_PredictedPositions[i] - samplePosition).Length();
        if (dist >= SmoothingRadius) return;

        viscosity += (m_Velocities[i] - sampleVelocity) * ViscositySmoothing(SmoothingRadius, dist);
    });

    return viscosity;
}
