#pragma once

#include "GLIM/Graphics.hpp"

#include "Simulation.hpp"

class Application {
private:
    void setupViewport();

    void renderParticles() const;

    // ctx
    mutable gl::Window m_Window;
    gl::Clock m_Clock;
    gl::Profiler m_Perft;

    // sim
    sim::Engine m_Simulation;
    bool m_SimulationRunning{false};

    // render
    gl::Shader m_Shader;
    mutable gl::VertexArray m_Vao;

public:
    Application();

    void HandleEvents();
    void Update();
    void Render() const;

    [[nodiscard]]
    bool IsRunning() const {
        return m_Window.isOpen();
    }
};
