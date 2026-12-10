#pragma once

#include <vector>
#include <filesystem>

#include "GLIM/Graphics/SSBO.hpp"
#include "GLIM/Graphics/Shader.hpp"

#include "GLIM/System/Vector2.hpp"
using vec2f = gl::Vector2f;
using vec2i = gl::Vector2i;
using vec2u = gl::Vector2u;

namespace sim {
    constexpr inline float Gravity = 12.f;
    constexpr inline float Damping = 0.95f;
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

    // ssbo bindings, the shaders in Resources/Shaders/Compute use the same ones
    namespace binding {
        constexpr inline unsigned int Positions = 0u;
        constexpr inline unsigned int PredictedPositions = 1u;
        constexpr inline unsigned int Velocities = 2u;
        constexpr inline unsigned int Densities = 3u;
        constexpr inline unsigned int SpatialIndices = 4u;
        constexpr inline unsigned int SpatialOffsets = 5u;
        constexpr inline unsigned int Viscosities = 6u;
    }

    class Engine {
    private:
        struct SpatialEntry {
            unsigned int index;
            unsigned int hash;
            unsigned int key;
        };

        static_assert(sizeof(SpatialEntry) == 12, "spatial entry has to match the struct in the shaders");

        // sorts particles by the hash of their cell so neighbours can be looked up
        void updateSpatialHash();

        // brings the particles back from the gpu so more of them can be spawned
        void download();

        std::vector<vec2f> m_Positions;
        std::vector<vec2f> m_Velocities;

        unsigned int m_Count{0u};

        // spatial entries get padded to a power of two so they can be sorted
        unsigned int m_PaddedCount{0u};

        // particles were spawned since the last upload,
        // m_Positions and m_Velocities are only up to date while this is set
        bool m_Dirty{false};

        gl::SSBO m_PositionsBuffer{binding::Positions};
        gl::SSBO m_PredictedPositionsBuffer{binding::PredictedPositions};
        gl::SSBO m_VelocitiesBuffer{binding::Velocities};

        // x - density, y - near density
        gl::SSBO m_DensitiesBuffer{binding::Densities};

        gl::SSBO m_ViscositiesBuffer{binding::Viscosities};

        // spatial hash
        gl::SSBO m_SpatialIndicesBuffer{binding::SpatialIndices};
        gl::SSBO m_SpatialOffsetsBuffer{binding::SpatialOffsets};

        gl::ComputeShader m_ForcesShader;
        gl::ComputeShader m_HashShader;
        gl::ComputeShader m_SortLocalShader;
        gl::ComputeShader m_SortGlobalShader;
        gl::ComputeShader m_SortMergeShader;
        gl::ComputeShader m_OffsetsShader;
        gl::ComputeShader m_DensityShader;
        gl::ComputeShader m_PressureShader;
        gl::ComputeShader m_ViscosityShader;
        gl::ComputeShader m_IntegrateShader;

        vec2f m_InteractionPoint;
        float m_InteractionStrength{0.f};

        vec2u m_Viewport;

    public:
        [[nodiscard]]
        bool LoadShaders(const std::filesystem::path& directory);

        void SetViewport(unsigned int width, unsigned int height);

        void SpawnParticle(vec2f position);

        // spawns a cube of `dim` x `dim` particles centered in viewport
        void SpawnCube(int dim);

        // strength of 0 turns the interaction off
        void SetInteraction(vec2f point, float strength);

        // moves the spawned particles to the gpu
        void Upload();

        void Step(float deltaTime);

        // loop over every particle and accumulate
        // their influence (if any) towards density of this point in space
        [[nodiscard]]
        float DensityAt(vec2f point) const;

        [[nodiscard]]
        const gl::SSBO& GetPositions() const {
            return m_PositionsBuffer;
        }
    };
}
