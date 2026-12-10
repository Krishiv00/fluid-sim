#include "Application.hpp"

void Application::setupViewport() {
    const vec2u size = m_Window.GetSize();
    if (size.x == 0u || size.y == 0u) return;

    gl::Camera2D camera{vec2f(), vec2f(size)};
    camera.SetZoom(sim::SimScale);

    m_Simulation.SetViewport(size.x / sim::SimScale, size.y / sim::SimScale);

    m_Shader.Use();
    m_Shader.SetUniform("u_Camera", camera);
}

Application::Application() {
    m_Window.Create(
        1280, 720, "Fluid Simulation", gl::Mode::Mode2D,
        gl::Style::Default, gl::State::Windowed
    );

    m_Window.SetFullscreen(true);

    (void)m_Shader.LoadFromFile(
        "Resources/Shaders/vert.glsl",
        "Resources/Shaders/frag.glsl"
    );

    m_Shader.Use();
    m_Shader.SetUniform<float>("u_Radius", sim::ParticleRadius * sim::SimScale);
    m_Shader.SetUniform<float>("u_VelocityMax", sim::VelocityDisplayMax);

    (void)m_Simulation.LoadShaders("Resources/Shaders/Compute");

    setupViewport();

    m_Simulation.SpawnCube(60);
    m_Simulation.Upload();

    m_Vao.SetPrimitiveType(gl::PrimitiveType::Points);
    m_Vao.PushLayout<float>(2); // position
}

void Application::HandleEvents() {
    while (const auto event = m_Window.PollEvents()) {
        if (event->is<gl::Event::Resized>()) {
            setupViewport();
        }

        else if (const auto* key = event->getIf<gl::Event::KeyPressed>()) {
            if (key->Scancode == gl::Keyboard::Scancode::Escape) {
                m_Window.Close();
            } else if (key->Scancode == gl::Keyboard::Scancode::Enter) {
                m_SimulationRunning ^= 1;
            } else if (key->Scancode == gl::Keyboard::Scancode::F11) {
                m_Window.SetFullscreen(!m_Window.GetFullscreen());
                setupViewport();
            }
        }
    }
}

void Application::Update() {
    const float deltaTime = m_Clock.Restart();

    // mouse interaction, left button pulls particles and right button pushes them
    const bool pulling = gl::Mouse::IsButtonPressed(gl::Mouse::Button::Left);
    const bool pushing = gl::Mouse::IsButtonPressed(gl::Mouse::Button::Right);

    float strength = 0.f;
    if (pushing) strength = -sim::InteractionStrength;
    else if (pulling) strength = sim::InteractionStrength;

    const vec2f mousePos = vec2f(gl::Mouse::GetPosition(m_Window)) / sim::SimScale;

    m_Simulation.SetInteraction(mousePos, strength);

    if (m_SimulationRunning) {
        constexpr int Steps = 3;
        const float stepDelta = deltaTime / static_cast<float>(Steps);
        for (int i = 0; i < Steps; ++i) m_Simulation.Step(stepDelta);
    }

    if (m_Perft.Tick()) {
        m_Window.SetTitle("Fluid Simulation | Fps: " + std::to_string(m_Perft.GetAverageFPS()));
    }
}

void Application::Render() const {
    m_Window.Clear(gl::Color::Black, false);

    m_Shader.Use();
    m_Vao.Draw(m_Simulation.GetPositions());

    m_Window.Display();
}
