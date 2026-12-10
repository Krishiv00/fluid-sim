#include "Simulation.hpp"

using namespace sim;

void Engine::SetViewport(unsigned int width, unsigned int height) {
    m_Viewport = vec2u(width, height);
}

void Engine::SpawnParticle(vec2f position) {
    m_Positions.push_back(position);
    m_PredictedPositions.push_back(position);
    m_Velocities.push_back(vec2f());
    m_Densities.push_back(vec2f());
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

void Engine::Step(float deltaTime) {
    // external forces and position prediction
    for (int i = 0; i < m_Positions.size(); ++i) {
        m_Velocities[i] += externalForces(m_Positions[i], m_Velocities[i]) * deltaTime;
        m_PredictedPositions[i] = m_Positions[i] + m_Velocities[i] * PredictionFactor;
    }

    updateSpatialHash();

    // density caching
    for (int i = 0; i < m_Positions.size(); ++i) {
        m_Densities[i] = densityFor(i);
    }

    // applying preassure force
    for (int i = 0; i < m_Positions.size(); ++i) {
        const vec2f preassure = preassureFor(i);
        const vec2f acceleration = preassure / m_Densities[i].x;
        m_Velocities[i] += acceleration * deltaTime;
    }

    // applying viscosity
    // (computed for everyone before applying so the order of particles does not matter)
    std::vector<vec2f> viscosity(m_Positions.size());
    for (int i = 0; i < m_Positions.size(); ++i) {
        viscosity[i] = viscosityFor(i);
    }

    for (int i = 0; i < m_Positions.size(); ++i) {
        m_Velocities[i] += viscosity[i] * Viscosity * deltaTime;
    }

    // applying movement and handling collisions
    for (int i = 0; i < m_Positions.size(); ++i) {
        vec2f& position = m_Positions[i];
        vec2f& velocity = m_Velocities[i];

        position += velocity * deltaTime;
        boxCollisions(position, velocity);
    }
}
