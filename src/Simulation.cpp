#include <algorithm>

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
    shader.SetUniform<float>("u_CellSize", CellSize);
    shader.SetUniform<int>("u_Reach", CellsPerRadius);
}

bool Engine::LoadShaders(const std::filesystem::path& directory) {
    struct Entry {
        gl::ComputeShader& shader;
        const char* filename;
    };

    const Entry entries[] = {
        {m_PredictShader, "predict.glsl"},
        {m_ScanShader, "scan.glsl"},
        {m_ReorderShader, "reorder.glsl"},
        {m_DensityShader, "density.glsl"},
        {m_SolveShader, "solve.glsl"}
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
    m_GridDirty = true;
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

    m_PositionsBuffer.Upload(m_Positions);
    m_VelocitiesBuffer.Upload(m_Velocities);

    m_SortedParticlesBuffer.Allocate(m_Count * 2u * sizeof(vec2f));
    m_PredictedPositionsBuffer.Allocate(m_Count * sizeof(vec2f));
    m_DensitiesBuffer.Allocate(m_Count * sizeof(vec2f));
    m_ParticleCellsBuffer.Allocate(m_Count * 2u * sizeof(unsigned int));

    // the shaders only need the count when it changes
    for (const gl::ComputeShader* shader : {
        &m_PredictShader, &m_ReorderShader, &m_DensityShader, &m_SolveShader
    }) {
        shader->Use();
        shader->SetUniform<unsigned int>("u_Count", m_Count);
    }

    m_Dirty = false;
}

void Engine::updateGrid() {
    constexpr unsigned int MaxCells = 256u * 256u - 1u;

    const unsigned int width = std::min(static_cast<unsigned int>(m_Viewport.x / CellSize) + 1u, MaxCells);
    const unsigned int height = std::min(static_cast<unsigned int>(m_Viewport.y / CellSize) + 1u, MaxCells / width);

    m_CellBlocks = (width * height + 1u + 255u) / 256u;

    m_CellsBuffer.Allocate(m_CellBlocks * 256u * sizeof(unsigned int));
    m_BlockSumsBuffer.Allocate(m_CellBlocks * sizeof(unsigned int));

    for (const gl::ComputeShader* shader : {&m_PredictShader, &m_DensityShader, &m_SolveShader}) {
        shader->Use();
        shader->SetUniform<int>("u_GridSize", static_cast<int>(width), static_cast<int>(height));
    }

    m_SolveShader.SetUniform<vec2f>("u_Viewport", vec2f(m_Viewport));

    m_GridDirty = false;
}

void Engine::sortParticles() {
    for (unsigned int pass = 0u; pass < 3u; ++pass) {
        m_ScanShader.Use();
        m_ScanShader.SetUniform<unsigned int>("u_Pass", pass);
        m_ScanShader.Dispatch(pass == 1u ? 1u : m_CellBlocks);
        gl::Barrier(gl::BarrierType::Storage);
    }

    m_ReorderShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);
}

void Engine::Step(float deltaTime) {
    Upload();

    if (m_Count == 0u) return;
    if (m_GridDirty) updateGrid();

    gl::Barrier(gl::BarrierType::BufferUpdate);
    m_CellsBuffer.Clear();

    // external forces, position prediction and cell counting
    m_PredictShader.Use();
    m_PredictShader.SetUniform<float>("u_DeltaTime", deltaTime);
    m_PredictShader.SetUniform<vec2f>("u_InteractionPoint", m_InteractionPoint);
    m_PredictShader.SetUniform<float>("u_InteractionStrength", m_InteractionStrength);
    m_PredictShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);

    sortParticles();

    // density caching
    m_DensityShader.DispatchThreads(m_Count);
    gl::Barrier(gl::BarrierType::Storage);

    // pressure, viscosity, movement and collisions
    m_SolveShader.Use();
    m_SolveShader.SetUniform<float>("u_DeltaTime", deltaTime);
    m_SolveShader.DispatchThreads(m_Count);

    // the positions are drawn straight from the buffer
    gl::Barrier(gl::BarrierType::Storage | gl::BarrierType::VertexAttributes);
}
