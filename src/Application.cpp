#include "Application.hpp"

void Application::setupViewport() {
    const vec2u size = m_Window.GetSize();
    if (size.x == 0u || size.y == 0u) return;

    gl::Camera2D camera{vec2f(), vec2f(size)};
    camera.SetZoom(sim::SimScale);

    m_Simulation.SetViewport(size.x / sim::SimScale, size.y / sim::SimScale);

    m_Renderer.SetCamera(camera);

    setupBackground(size.x, size.y);
}

void Application::setupBackground(unsigned int width, unsigned int height) {
    if (!m_Background.Create(width, height, gl::RenderTarget::Format::RGBA8)) return;

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);

    const bool blending = glIsEnabled(GL_BLEND);

    m_BackgroundShader.Use();
    m_BackgroundShader.SetUniform<float>("u_Resolution", static_cast<float>(width), static_cast<float>(height));

    m_Background.Bind();
    glDisable(GL_BLEND);

    m_Screen.DrawEmpty(3);

    gl::RenderTarget::Unbind();
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

    if (blending) glEnable(GL_BLEND);
}

void Application::setRenderMode(sim::RenderMode mode) {
    if (!m_Renderer.SetMode(mode)) return;

    m_Window.SetTitle(std::string("Fluid Simulation | ") + sim::render::Name(mode));
}

Application::Application() {
    m_Window.Create(
        1280, 720, "Fluid Simulation", gl::Mode::Mode2D,
        gl::Style::Default, gl::State::Windowed
    );

    m_Window.SetFullscreen(true);

    (void)m_BackgroundShader.LoadFromFile(
        "Resources/Shaders/fullscreen_vert.glsl",
        "Resources/Shaders/background_frag.glsl"
    );

    m_BackgroundShader.Use();
    m_BackgroundShader.SetUniform<float>("u_TileSize", sim::SimScale);

    (void)m_Renderer.Load("Resources/Shaders", DefaultRenderMode);
    (void)m_Simulation.LoadShaders("Resources/Shaders/Compute");

    setupViewport();

    m_Simulation.SpawnCube(70);
    m_Simulation.Upload();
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
            } else if (key->Scancode == gl::Keyboard::Scancode::Num1) {
                setRenderMode(sim::RenderMode::Simple);
            } else if (key->Scancode == gl::Keyboard::Scancode::Num2) {
                setRenderMode(sim::RenderMode::Debug);
            } else if (key->Scancode == gl::Keyboard::Scancode::Num3) {
                setRenderMode(sim::RenderMode::Balanced);
            } else if (key->Scancode == gl::Keyboard::Scancode::Num4) {
                setRenderMode(sim::RenderMode::Max);
            } else if (key->Scancode == gl::Keyboard::Scancode::Tab) {
                const int next = (static_cast<int>(m_Renderer.GetMode()) + 1) % sim::render::ModeCount;
                setRenderMode(static_cast<sim::RenderMode>(next));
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
        constexpr int Steps = 1;
        const float stepDelta = deltaTime / static_cast<float>(Steps);
        for (int i = 0; i < Steps; ++i) m_Simulation.Step(stepDelta);
    }

    if (m_Perft.Tick()) {
        m_Window.SetTitle(
            std::string("Fluid Simulation | ") + sim::render::Name(m_Renderer.GetMode()) +
            " | Fps: " + std::to_string(m_Perft.GetAverageFPS())
        );
    }
}

void Application::Render() const {
    m_Window.Clear(gl::Color::Black, false);

    m_Renderer.Draw(m_Simulation.GetPositions(), m_Background);

    m_Window.Display();
}
