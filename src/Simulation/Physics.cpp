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

#pragma region SpatialHash

void Engine::updateSpatialHash() {
    m_HashShader.Use();
    m_HashShader.DispatchThreads(m_PaddedCount);
    gl::Barrier(gl::BarrierType::Storage);

    const unsigned int blockSize = m_SortLocalShader.GetLocalSize().x * 2u;
    const unsigned int blocks = m_PaddedCount / blockSize;

    m_SortLocalShader.Dispatch(blocks);
    gl::Barrier(gl::BarrierType::Storage);

    for (unsigned int k = blockSize * 2u; k <= m_PaddedCount; k <<= 1u) {
        for (unsigned int j = k >> 1u; j >= blockSize; j >>= 1u) {
            m_SortGlobalShader.Use();
            m_SortGlobalShader.SetUniform<unsigned int>("u_K", k);
            m_SortGlobalShader.SetUniform<unsigned int>("u_J", j);
            m_SortGlobalShader.DispatchThreads(m_PaddedCount / 2u);
            gl::Barrier(gl::BarrierType::Storage);
        }

        m_SortMergeShader.Use();
        m_SortMergeShader.SetUniform<unsigned int>("u_K", k);
        m_SortMergeShader.Dispatch(blocks);
        gl::Barrier(gl::BarrierType::Storage);
    }

    m_OffsetsShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);
}

#pragma region Density

float Engine::DensityAt(vec2f point) const {
    // positions live on the gpu
    std::vector<vec2f> positions(m_Count);

    if (m_Count) m_PositionsBuffer.Download(positions.data(), positions.size() * sizeof(vec2f));

    float density = 0.f;

    for (const vec2f position : positions) {
        const float dist = (position - point).Length();
        density += Smoothing(SmoothingRadius, dist);
    }

    return density;
}
