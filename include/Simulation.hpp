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
    constexpr inline float RestDensity = 40.f;
    constexpr inline float Pressure = 1000.f;
    constexpr inline float NearPressure = 18.f;
    constexpr inline float Viscosity = 0.06f;
    constexpr inline float PredictionFactor = 1.f / 120.f;
    constexpr inline float InteractionRadius = 3.f;
    constexpr inline float InteractionStrength = 150.f;

    constexpr inline float ParticleRadius = 0.075f;
    constexpr inline float ParticleSpacing = 0.01f;

    constexpr inline float VelocityDisplayMax = 6.5f;

    constexpr inline float SimScale = 80.f;

    constexpr inline int CellsPerRadius = 2;
    constexpr inline float CellSize = SmoothingRadius / CellsPerRadius;

    // ssbo bindings, the shaders in Resources/Shaders/Compute use the same ones
    namespace binding {
        constexpr inline unsigned int Positions = 0u;
        constexpr inline unsigned int Velocities = 1u;
        constexpr inline unsigned int SortedParticles = 2u;
        constexpr inline unsigned int PredictedPositions = 3u;
        constexpr inline unsigned int Densities = 4u;
        constexpr inline unsigned int ParticleCells = 5u;
        constexpr inline unsigned int Cells = 6u;
        constexpr inline unsigned int BlockSums = 7u;
    }

    class Engine {
    private:
        // resizes the grid to cover the viewport
        void updateGrid();

        // counting sort of the particles by their grid cell, so neighbours can be looked up
        void sortParticles();

        // brings the particles back from the gpu so more of them can be spawned
        void download();

        std::vector<vec2f> m_Positions;
        std::vector<vec2f> m_Velocities;

        unsigned int m_Count{0u};

        unsigned int m_CellBlocks{0u};

        // the viewport changed since the grid was made
        bool m_GridDirty{true};

        // particles were spawned since the last upload,
        // m_Positions and m_Velocities are only up to date while this is set
        bool m_Dirty{false};

        gl::SSBO m_PositionsBuffer{binding::Positions};
        gl::SSBO m_VelocitiesBuffer{binding::Velocities};

        gl::SSBO m_SortedParticlesBuffer{binding::SortedParticles};
        gl::SSBO m_PredictedPositionsBuffer{binding::PredictedPositions};

        // x - density, y - near density
        gl::SSBO m_DensitiesBuffer{binding::Densities};

        // grid
        gl::SSBO m_ParticleCellsBuffer{binding::ParticleCells};
        gl::SSBO m_CellsBuffer{binding::Cells};
        gl::SSBO m_BlockSumsBuffer{binding::BlockSums};

        gl::ComputeShader m_PredictShader;
        gl::ComputeShader m_ScanShader;
        gl::ComputeShader m_ReorderShader;
        gl::ComputeShader m_DensityShader;
        gl::ComputeShader m_SolveShader;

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

        [[nodiscard]]
        const gl::SSBO& GetPositions() const {
            return m_PositionsBuffer;
        }
    };
}
