#pragma once

#include <filesystem>

#include "GLIM/Graphics.hpp"

#include "Simulation.hpp"

namespace sim {
    enum class RenderMode {
        Simple,     // plain balls
        Debug,      // balls coloured by their speed
        Balanced,   // water, a good mix of looks and speed
        Max         // water with every extra, the prettiest and the slowest
    };

    namespace render {
        inline constexpr int ModeCount = 4;

        [[nodiscard]]
        constexpr const char* Name(RenderMode mode) {
            switch (mode) {
            case RenderMode::Simple: return "Particles (simple)";
            case RenderMode::Debug: return "Debug";
            case RenderMode::Balanced: return "Water (balanced)";
            case RenderMode::Max: return "Water (max quality)";
            }

            return "";
        }

        [[nodiscard]]
        constexpr bool IsWater(RenderMode mode) {
            return mode == RenderMode::Balanced || mode == RenderMode::Max;
        }

        struct WaterSettings {
            float splatRadius;
            float fieldScale;
            float threshold;
        };

        [[nodiscard]]
        constexpr WaterSettings Settings(RenderMode mode) {
            if (mode == RenderMode::Max) return {2.2f, 0.5f, 0.4f};
            return {1.9f, 0.4f, 0.45f};
        }
    }

    class FluidRenderer {
    private:
        void loadResources();
        void unloadResources();

        RenderMode m_Mode{RenderMode::Balanced};
        std::filesystem::path m_Directory;
        bool m_Loaded{false};

        gl::VertexArray m_Vao;

        gl::Shader m_ParticleShader;

        // water only
        gl::Shader m_FluidShader;
        gl::RenderTarget m_Field;
        gl::VertexArray m_Screen{gl::PrimitiveType::Triangles};

        glm::mat4 m_ViewProjection{1.f};

        gl::Clock m_Clock;

        int m_Width{0};
        int m_Height{0};

    public:
        [[nodiscard]]
        bool Load(const std::filesystem::path& directory, RenderMode mode);

        [[nodiscard]]
        bool SetMode(RenderMode mode);

        [[nodiscard]]
        RenderMode GetMode() const {
            return m_Mode;
        }

        void SetCamera(const gl::Camera& camera);

        void Draw(const gl::SSBO& positions, const gl::RenderTarget& background);
    };
}
