#include <algorithm>
#include <iostream>

#include "FluidRenderer.hpp"

using namespace sim;

static void CreateTarget(
    unsigned int& texture, unsigned int& fbo,
    int width, int height,
    int internalFormat, unsigned int format, unsigned int type
) {
    if (texture) glDeleteTextures(1, &texture);
    glGenTextures(1, &texture);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, nullptr);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (!fbo) glGenFramebuffers(1, &fbo);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);

#ifndef NDEBUG
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[FLUID RENDERER] framebuffer is not complete" << std::endl;
    }
#endif

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

FluidRenderer::~FluidRenderer() {
    if (m_Field) glDeleteTextures(1, &m_Field);
    if (m_Background) glDeleteTextures(1, &m_Background);
    if (m_FieldFbo) glDeleteFramebuffers(1, &m_FieldFbo);
    if (m_BackgroundFbo) glDeleteFramebuffers(1, &m_BackgroundFbo);
    if (m_ScreenVao) glDeleteVertexArrays(1, &m_ScreenVao);
}

bool FluidRenderer::Load(const std::filesystem::path& directory) {
    bool success = true;

    success &= m_SplatShader.LoadFromFile(directory / "splat_vert.glsl", directory / "splat_frag.glsl");
    success &= m_FluidShader.LoadFromFile(directory / "fluid_vert.glsl", directory / "fluid_frag.glsl");
    success &= m_BackgroundShader.LoadFromFile(directory / "fluid_vert.glsl", directory / "background_frag.glsl");

    m_SplatShader.Use();
    m_SplatShader.SetUniform<float>("u_Radius", render::SplatRadius * render::FieldScale);
    m_SplatShader.SetUniform<float>("u_VelocityMax", VelocityDisplayMax);

    m_FluidShader.Use();
    m_FluidShader.SetUniform<int>("u_Field", 0);
    m_FluidShader.SetUniform<int>("u_Background", 1);
    m_FluidShader.SetUniform<float>("u_BulkDensity", render::BulkDensity);
    m_FluidShader.SetUniform<float>("u_Threshold", render::Threshold);

    m_BackgroundShader.Use();
    m_BackgroundShader.SetUniform<float>("u_TileSize", SimScale);

    m_Vao.SetPrimitiveType(gl::PrimitiveType::Points);
    m_Vao.PushLayout<float>(2); // position

    glGenVertexArrays(1, &m_ScreenVao);

    return success;
}

void FluidRenderer::SetCamera(const gl::Camera& camera) {
    m_SplatShader.Use();
    m_SplatShader.SetUniform("u_Camera", camera);
}

void FluidRenderer::resize(int width, int height) {
    m_Width = width;
    m_Height = height;

    m_FieldWidth = std::max(1, static_cast<int>(width * render::FieldScale));
    m_FieldHeight = std::max(1, static_cast<int>(height * render::FieldScale));

    CreateTarget(m_Field, m_FieldFbo, m_FieldWidth, m_FieldHeight, GL_RG16F, GL_RG, GL_FLOAT);
    CreateTarget(m_Background, m_BackgroundFbo, width, height, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);

    const float fWidth = static_cast<float>(width);
    const float fHeight = static_cast<float>(height);

    m_BackgroundShader.Use();
    m_BackgroundShader.SetUniform<float>("u_Resolution", fWidth, fHeight);

    glBindFramebuffer(GL_FRAMEBUFFER, m_BackgroundFbo);
    glViewport(0, 0, width, height);
    glDisable(GL_BLEND);

    glBindVertexArray(m_ScreenVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    m_FluidShader.Use();
    m_FluidShader.SetUniform<float>("u_Resolution", fWidth, fHeight);
}

void FluidRenderer::Draw(const gl::SSBO& positions) {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);

    if (viewport[2] <= 0 || viewport[3] <= 0) return;
    if (viewport[2] != m_Width || viewport[3] != m_Height) {
        resize(viewport[2], viewport[3]);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_FieldFbo);
    glViewport(0, 0, m_FieldWidth, m_FieldHeight);
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);

    glBlendFunc(GL_ONE, GL_ONE);

    m_SplatShader.Use();
    m_Vao.Draw(positions);

    // back to the window
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_Background);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_Field);

    m_FluidShader.Use();
    glBindVertexArray(m_ScreenVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_BLEND);
}
