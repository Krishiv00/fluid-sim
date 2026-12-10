#include <algorithm>
#include <cmath>
#include <string>

#include "FluidRenderer.hpp"

using namespace sim;

namespace {
    constexpr unsigned int FieldUnit = 0u;
    constexpr unsigned int BackgroundUnit = 1u;

    float RestSpacing() {
        return SimScale / std::sqrt(RestDensity);
    }

    float BulkDensity(const render::WaterSettings& settings) {
        return 3.14159265f * settings.splatRadius * settings.splatRadius * 0.25f;
    }

    struct ModeShaders {
        const char* particleVert;
        const char* particleFrag;
        const char* waterFrag;
    };

    ModeShaders Shaders(RenderMode mode) {
        switch (mode) {
            case RenderMode::Simple: return {"ball_vert.glsl", "ball_frag.glsl", nullptr};
            case RenderMode::Debug: return {"ball_speed_vert.glsl", "ball_speed_frag.glsl", nullptr};
            case RenderMode::Balanced: return {"splat_vert.glsl", "splat_frag.glsl", "water_frag.glsl"};
            case RenderMode::Max: return {"splat_vert.glsl", "splat_frag.glsl", "water_max_frag.glsl"};
        }

        return {};
    }
}

bool FluidRenderer::Load(const std::filesystem::path& directory, RenderMode mode) {
    m_Directory = directory;
    m_Mode = mode;

    m_Vao.SetPrimitiveType(gl::PrimitiveType::Points);
    m_Vao.PushLayout<float>(2); // position

    loadResources();

    return m_Loaded;
}

bool FluidRenderer::SetMode(RenderMode mode) {
    if (mode == m_Mode && m_Loaded) return true;

    unloadResources();

    m_Mode = mode;
    loadResources();

    return m_Loaded;
}

void FluidRenderer::loadResources() {
    const render::WaterSettings settings = render::Settings(m_Mode);
    const ModeShaders files = Shaders(m_Mode);
    const bool water = render::IsWater(m_Mode);

    bool success = m_ParticleShader.LoadFromFile(m_Directory / files.particleVert, m_Directory / files.particleFrag);

    // balls are drawn at the size of the particle, the blobs of the water at the size of the field
    const float radius = water ? settings.splatRadius * RestSpacing() * settings.fieldScale : ParticleRadius * SimScale;

    m_ParticleShader.Use();
    m_ParticleShader.SetUniform<float>("u_Radius", radius);
    m_ParticleShader.SetUniform<float>("u_VelocityMax", VelocityDisplayMax);
    m_ParticleShader.SetUniform<glm::mat4>("u_Camera", m_ViewProjection);

    if (water) {
        success &= m_FluidShader.LoadFromFile(m_Directory / "fullscreen_vert.glsl", m_Directory / files.waterFrag);

        m_FluidShader.Use();
        m_FluidShader.SetUniform<int>("u_Field", FieldUnit);
        m_FluidShader.SetUniform<int>("u_Background", BackgroundUnit);
        m_FluidShader.SetUniform<float>("u_BulkDensity", BulkDensity(settings));
        m_FluidShader.SetUniform<float>("u_Threshold", settings.threshold);
    }

    // the field is made by the first draw, it needs the size of the window
    m_Width = 0;
    m_Height = 0;

    m_Loaded = success;
}

void FluidRenderer::unloadResources() {
    m_ParticleShader = gl::Shader();
    m_FluidShader = gl::Shader();
    m_Field.Release();

    m_Loaded = false;
}

void FluidRenderer::SetCamera(const gl::Camera& camera) {
    m_ViewProjection = camera.GetVP();

    if (!m_Loaded) return;

    m_ParticleShader.Use();
    m_ParticleShader.SetUniform<glm::mat4>("u_Camera", m_ViewProjection);
}

void FluidRenderer::Draw(const gl::SSBO& positions, const gl::RenderTarget& background) {
    if (!m_Loaded) return;

    // the textures always match the framebuffer, the window keeps the viewport up to date
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);

    if (viewport[2] <= 0 || viewport[3] <= 0) return;

    // balls are drawn straight over the background
    if (!render::IsWater(m_Mode)) {
        background.BlitToWindow();

        m_ParticleShader.Use();
        m_Vao.Draw(positions);

        return;
    }

    const render::WaterSettings settings = render::Settings(m_Mode);
    const bool mipmaps = m_Mode == RenderMode::Max;

    if (viewport[2] != m_Width || viewport[3] != m_Height) {
        // density and speed only need two channels, the max quality water reads blurred copies from the mipmaps
        const bool created = m_Field.Create(
            std::max(1u, static_cast<unsigned int>(viewport[2] * settings.fieldScale)),
            std::max(1u, static_cast<unsigned int>(viewport[3] * settings.fieldScale)),
            gl::RenderTarget::Format::RG16F, mipmaps
        );

        if (!created) return;

        m_Width = viewport[2];
        m_Height = viewport[3];

        m_FluidShader.Use();
        m_FluidShader.SetUniform<float>("u_Resolution", static_cast<float>(m_Width), static_cast<float>(m_Height));
    }

    // pass 1, the blobs add up instead of covering each other
    m_Field.Bind();
    m_Field.Clear();

    glBlendFunc(GL_ONE, GL_ONE);

    m_ParticleShader.Use();
    m_Vao.Draw(positions);

    // pass 2, back to the window, one triangle over all of it
    gl::RenderTarget::Unbind();
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);

    if (mipmaps) m_Field.GenerateMipmaps();

    m_Field.BindTexture(FieldUnit);
    background.BindTexture(BackgroundUnit);

    m_FluidShader.Use();
    if (mipmaps) m_FluidShader.SetUniform<float>("u_Time", m_Clock.GetElapsedTime());

    m_Screen.DrawEmpty(3);

    glEnable(GL_BLEND);
}
