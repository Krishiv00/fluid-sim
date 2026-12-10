#pragma once

#include <vector>

#include "GLIM/System/Vector2.hpp"
using vec2f = gl::Vector2f;
using vec2i = gl::Vector2i;
using vec2u = gl::Vector2u;

namespace sim {
    constexpr inline float Gravity = 12.f;
    constexpr inline float Damping = 0.7f;
    constexpr inline float SmoothingRadius = 0.35f;
    constexpr inline float RestDensity = 55.f;
    constexpr inline float Pressure = 500.f;
    constexpr inline float NearPressure = 18.f;
    constexpr inline float Viscosity = 0.06f;
    constexpr inline float PredictionFactor = 1.f / 120.f;
    constexpr inline float InteractionRadius = 2.f;
    constexpr inline float InteractionStrength = 90.f;

    constexpr inline float ParticleRadius = 0.05f;
    constexpr inline float ParticleSpacing = 0.008f;

    constexpr inline float SimScale = 80.f;

    class Engine {
    private:
        struct SpatialEntry {
            unsigned int index;
            unsigned int hash;
            unsigned int key;
        };

        // sorts particles by the hash of their cell so neighbours can be looked up
        void updateSpatialHash();

        // calls fn(index) for every particle in the 3x3 cells around point
        template <typename Fn>
        void forEachNeighbour(vec2f point, Fn&& fn) const;

        // gravity, plus the mouse pulling (strength > 0) or pushing (strength < 0) particles
        vec2f externalForces(vec2f position, vec2f velocity) const;

        // loop over neighbouring particles and accumulate
        // their influence (if any) towards this particle's density (x) and near density (y)
        vec2f densityFor(std::size_t idx) const;
        vec2f preassureFor(std::size_t idx) const;
        vec2f viscosityFor(std::size_t idx) const;

        void boxCollisions(vec2f& position, vec2f& velocity);

        std::vector<vec2f> m_Positions;
        std::vector<vec2f> m_PredictedPositions;
        std::vector<vec2f> m_Velocities;

        // x - density, y - near density
        std::vector<vec2f> m_Densities;

        // spatial hash, same layout as a gpu buffer
        std::vector<SpatialEntry> m_SpatialIndices;
        std::vector<unsigned int> m_SpatialOffsets;

        vec2f m_InteractionPoint;
        float m_InteractionStrength{0.f};

        vec2u m_Viewport;

    public:
        void SetViewport(unsigned int width, unsigned int height);

        void SpawnParticle(vec2f position);

        // spawns a cube of `dim` x `dim` particles centered in viewport
        void SpawnCube(int dim);

        // strength of 0 turns the interaction off
        void SetInteraction(vec2f point, float strength);

        void Step(float deltaTime);

        // loop over every particle and accumulate
        // their influence (if any) towards density of this point in space
        [[nodiscard]]
        float DensityAt(vec2f point) const;

        [[nodiscard]]
        const std::vector<vec2f>& GetParticles() const {
            return m_Positions;
        }
    };
}
