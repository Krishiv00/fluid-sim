#pragma once

#include <cmath>
#include <filesystem>

#include "GLIM/Graphics.hpp"

#include "Simulation.hpp"

namespace sim {
    namespace render {
        inline const float RestSpacing = SimScale / std::sqrt(RestDensity);
        inline const float SplatRadius = 1.9f * RestSpacing;
        inline const float BulkDensity = 3.14159265f * SplatRadius * SplatRadius * 0.25f / (RestSpacing * RestSpacing);

        constexpr inline float FieldScale = 0.4f;
        constexpr inline float Threshold = 0.45f;
    }

    class FluidRenderer {
    private:
        void resize(int width, int height);

        gl::Shader m_SplatShader;
        gl::Shader m_FluidShader;
        gl::Shader m_BackgroundShader;

        gl::VertexArray m_Vao;

        unsigned int m_ScreenVao{0u};

        unsigned int m_FieldFbo{0u};
        unsigned int m_Field{0u};

        unsigned int m_BackgroundFbo{0u};
        unsigned int m_Background{0u};

        int m_Width{0};
        int m_Height{0};

        int m_FieldWidth{0};
        int m_FieldHeight{0};

    public:
        FluidRenderer() = default;

        FluidRenderer(const FluidRenderer&) = delete;
        FluidRenderer& operator=(const FluidRenderer&) = delete;

        ~FluidRenderer();

        [[nodiscard]]
        bool Load(const std::filesystem::path& directory);

        void SetCamera(const gl::Camera& camera);

        void Draw(const gl::SSBO& positions);
    };
}
