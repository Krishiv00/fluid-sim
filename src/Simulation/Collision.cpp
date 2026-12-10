#include "Simulation.hpp"

using namespace sim;

void Engine::boxCollisions(vec2f& position, vec2f& velocity) {
    const float minX = 0.f;
    const float maxX = static_cast<float>(m_Viewport.x);

    // left - right
    if (position.x < minX) {
        position.x = minX;
        velocity.x *= -Damping;
    } else if (position.x > maxX) {
        position.x = maxX;
        velocity.x *= -Damping;
    }

    const float minY = 0.f;
    const float maxY = static_cast<float>(m_Viewport.y);

    // top - bottom
    if (position.y < minY) {
        position.y = minY;
        velocity.y *= -Damping;
    } else if (position.y > maxY) {
        position.y = maxY;
        velocity.y *= -Damping;
    }
}
