#include <algorithm>
#include <iostream>

#include "FluidRenderer.hpp"

using namespace sim;

void FluidRenderer::createField(int width, int height) {
    if (m_Field) glDeleteTextures(1, &m_Field);
    glGenTextures(1, &m_Field);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_Field);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (!m_Fbo) glGenFramebuffers(1, &m_Fbo);

    glBindFramebuffer(GL_FRAMEBUFFER, m_Fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_Field, 0);

#ifndef NDEBUG
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[FLUID RENDERER] field framebuffer is not complete" << std::endl;
    }
#endif

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    m_Width = width;
    m_Height = height;
}

FluidRenderer::~FluidRenderer() {
    if (m_Field) glDeleteTextures(1, &m_Field);
    if (m_Fbo) glDeleteFramebuffers(1, &m_Fbo);
    if (m_ScreenVao) glDeleteVertexArrays(1, &m_ScreenVao);
}

bool FluidRenderer::Load(const std::filesystem::path& directory) {
    bool success = true;

    success &= m_SplatShader.LoadFromFile(directory / "splat_vert.glsl", directory / "splat_frag.glsl");
    success &= m_FluidShader.LoadFromFile(directory / "fluid_vert.glsl", directory / "fluid_frag.glsl");

    m_SplatShader.Use();
    m_SplatShader.SetUniform<float>("u_Radius", render::SplatRadius * render::FieldScale);
    m_SplatShader.SetUniform<float>("u_VelocityMax", VelocityDisplayMax);

    m_FluidShader.Use();
    m_FluidShader.SetUniform<int>("u_Field", 0);
    m_FluidShader.SetUniform<float>("u_BulkDensity", render::BulkDensity);
    m_FluidShader.SetUniform<float>("u_Threshold", render::Threshold);
    m_FluidShader.SetUniform<float>("u_TileSize", SimScale);

    m_Vao.SetPrimitiveType(gl::PrimitiveType::Points);
    m_Vao.PushLayout<float>(2); // position

    glGenVertexArrays(1, &m_ScreenVao);

    return success;
}

void FluidRenderer::SetCamera(const gl::Camera& camera) {
    m_SplatShader.Use();
    m_SplatShader.SetUniform("u_Camera", camera);
}

void FluidRenderer::Draw(const gl::SSBO& positions) {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);

    if (viewport[2] <= 0 || viewport[3] <= 0) return;

    const int fieldWidth = std::max(1, static_cast<int>(viewport[2] * render::FieldScale));
    const int fieldHeight = std::max(1, static_cast<int>(viewport[3] * render::FieldScale));

    if (fieldWidth != m_Width || fieldHeight != m_Height) createField(fieldWidth, fieldHeight);

    glBindFramebuffer(GL_FRAMEBUFFER, m_Fbo);
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);

    glBlendFunc(GL_ONE, GL_ONE);
    glViewport(0, 0, fieldWidth, fieldHeight);

    m_SplatShader.Use();
    m_Vao.Draw(positions);

    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

    // back to the window
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_Field);
    glGenerateMipmap(GL_TEXTURE_2D);

    m_FluidShader.Use();
    m_FluidShader.SetUniform<float>("u_Time", m_Clock.GetElapsedTime());
    m_FluidShader.SetUniform<float>("u_Resolution", static_cast<float>(viewport[2]), static_cast<float>(viewport[3]));

    glBindVertexArray(m_ScreenVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_BLEND);
}
