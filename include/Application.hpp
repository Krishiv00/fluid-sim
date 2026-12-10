#pragma once

#include "GLIM/Graphics.hpp"

#include "Simulation.hpp"
#include "FluidRenderer.hpp"

class Application {
private:
    void setupViewport();

    // ctx
    mutable gl::Window m_Window;
    gl::Clock m_Clock;
    gl::Profiler m_Perft;

    // sim
    sim::Engine m_Simulation;
    bool m_SimulationRunning{false};

    // render
    mutable sim::FluidRenderer m_Renderer;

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
