#include <algorithm>
#include <bit>

#include "Simulation.hpp"

using namespace sim;

static void ApplyParameters(const gl::ComputeShader& shader) {
    shader.Use();

    shader.SetUniform<float>("u_Gravity", Gravity);
    shader.SetUniform<float>("u_Damping", Damping);
    shader.SetUniform<float>("u_SmoothingRadius", SmoothingRadius);
    shader.SetUniform<float>("u_RestDensity", RestDensity);
    shader.SetUniform<float>("u_Pressure", Pressure);
    shader.SetUniform<float>("u_NearPressure", NearPressure);
    shader.SetUniform<float>("u_Viscosity", Viscosity);
    shader.SetUniform<float>("u_PredictionFactor", PredictionFactor);
    shader.SetUniform<float>("u_InteractionRadius", InteractionRadius);
}

bool Engine::LoadShaders(const std::filesystem::path& directory) {
    struct Entry {
        gl::ComputeShader& shader;
        const char* filename;
    };

    const Entry entries[] = {
        { m_ForcesShader, "forces.glsl" },
        { m_HashShader, "hash.glsl" },
        { m_SortLocalShader, "sort_local.glsl" },
        { m_SortGlobalShader, "sort_global.glsl" },
        { m_SortMergeShader, "sort_merge.glsl" },
        { m_OffsetsShader, "offsets.glsl" },
        { m_DensityShader, "density.glsl" },
        { m_PressureShader, "pressure.glsl" },
        { m_ViscosityShader, "viscosity.glsl" },
        { m_IntegrateShader, "integrate.glsl" }
    };

    bool success = true;

    for (const Entry& entry : entries) {
        if (entry.shader.LoadFromFile(directory / entry.filename)) ApplyParameters(entry.shader);
        else success = false;
    }

    return success;
}

void Engine::SetViewport(unsigned int width, unsigned int height) {
    m_Viewport = vec2u(width, height);
}

void Engine::SpawnParticle(vec2f position) {
    if (!m_Dirty) download();

    m_Positions.push_back(position);
    m_Velocities.push_back(vec2f());

    m_Dirty = true;
}

void Engine::SpawnCube(int dim) {
    const float spacing = ParticleRadius * 2.f + ParticleSpacing;

    const vec2f mid = vec2f(m_Viewport) * 0.5f;
    const vec2f offset = vec2f(dim - 1, dim - 1) * (spacing * 0.5f);
    const vec2f topleft = mid - offset;

    for (int i = 0; i < dim; ++i) {
        for (int j = 0; j < dim; ++j) {
            const vec2f position = topleft + vec2f(i, j) * spacing;
            SpawnParticle(position);
        }
    }
}

void Engine::SetInteraction(vec2f point, float strength) {
    m_InteractionPoint = point;
    m_InteractionStrength = strength;
}

void Engine::download() {
    m_Positions.resize(m_Count);
    m_Velocities.resize(m_Count);

    if (m_Count == 0u) return;

    m_PositionsBuffer.Download(m_Positions.data(), m_Positions.size() * sizeof(vec2f));
    m_VelocitiesBuffer.Download(m_Velocities.data(), m_Velocities.size() * sizeof(vec2f));
}

void Engine::Upload() {
    if (!m_Dirty) return;

    m_Count = static_cast<unsigned int>(m_Positions.size());

    const unsigned int blockSize = m_SortLocalShader.GetLocalSize().x * 2u;
    m_PaddedCount = std::max(std::bit_ceil(std::max(m_Count, 1u)), blockSize);

    m_PositionsBuffer.Upload(m_Positions);
    m_PredictedPositionsBuffer.Upload(m_Positions);
    m_VelocitiesBuffer.Upload(m_Velocities);

    m_DensitiesBuffer.Allocate(m_Count * sizeof(vec2f));
    m_ViscositiesBuffer.Allocate(m_Count * sizeof(vec2f));

    m_SpatialIndicesBuffer.Allocate(m_PaddedCount * sizeof(SpatialEntry));
    m_SpatialOffsetsBuffer.Allocate(m_Count * sizeof(unsigned int));

    // the shaders only need the count when it changes
    for (const gl::ComputeShader* shader : {
        &m_ForcesShader, &m_HashShader, &m_OffsetsShader, &m_DensityShader,
        &m_PressureShader, &m_ViscosityShader, &m_IntegrateShader
    }) {
        shader->Use();
        shader->SetUniform<unsigned int>("u_Count", m_Count);
    }

    m_Dirty = false;
}

void Engine::Step(float deltaTime) {
    Upload();

    if (m_Count == 0u) return;

    // external forces and position prediction
    m_ForcesShader.Use();
    m_ForcesShader.SetUniform<float>("u_DeltaTime", deltaTime);
    m_ForcesShader.SetUniform<vec2f>("u_InteractionPoint", m_InteractionPoint);
    m_ForcesShader.SetUniform<float>("u_InteractionStrength", m_InteractionStrength);
    m_ForcesShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);

    updateSpatialHash();

    // density caching
    m_DensityShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);

    // applying preassure force
    m_PressureShader.Use();
    m_PressureShader.SetUniform<float>("u_DeltaTime", deltaTime);
    m_PressureShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);

    // applying viscosity
    m_ViscosityShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);

    // applying movement and handling collisions
    m_IntegrateShader.Use();
    m_IntegrateShader.SetUniform<float>("u_DeltaTime", deltaTime);
    m_IntegrateShader.SetUniform<vec2f>("u_Viewport", vec2f(m_Viewport));
    m_IntegrateShader.DispatchThreads(m_Count);

    // the positions are drawn straight from the buffer
    gl::Barrier(gl::BarrierType::Storage | gl::BarrierType::VertexAttributes);
}
