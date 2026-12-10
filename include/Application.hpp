#pragma once

#include "GLIM/Graphics.hpp"

#include "Simulation.hpp"
#include "FluidRenderer.hpp"

class Application {
private:
    void setupViewport();
    void setupBackground(unsigned int width, unsigned int height);

    // ctx
    mutable gl::Window m_Window;
    gl::Clock m_Clock;
    gl::Profiler m_Perft;

    // sim
    sim::Engine m_Simulation;
    bool m_SimulationRunning{false};

    gl::Shader m_BackgroundShader;
    gl::RenderTarget m_Background;
    gl::VertexArray m_Screen{gl::PrimitiveType::Triangles};

    // render
    mutable sim::FluidRenderer m_Renderer;

    static constexpr sim::RenderMode DefaultRenderMode = sim::RenderMode::Balanced;
    void setRenderMode(sim::RenderMode mode);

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
