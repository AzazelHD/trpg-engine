#include "engine/core/App.h"
#include "engine/core/Window.h"
#include "engine/core/Log.h"
#include "engine/renderer/Font.h"
#include "engine/renderer/FontManager.h"
#include "engine/renderer/Color.h"
#include "engine/renderer/Renderer.h"
#include "engine/input/Input.h"
#include "engine/input/KeyCode.h"
#include "engine/scene/Scene.h"
#include "engine/statemachine/StateMachine.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <cmath>
#include <stdexcept>
#include <memory>
#include <string>

// SDL3/SDL.h is needed here for SDL_Init/SDL_Quit/SDL_ShowSimpleMessageBox
// and the frame-timing calls (SDL_GetTicksNS/SDL_DelayNS) used by the manual
// frame limiter. Frame clear/present go through Window's Renderer, not raw
// SDL_Renderer calls.

namespace
{
    Renderer *s_renderer = nullptr;
    Window *s_window = nullptr;
    StateMachine<Scene> *s_sceneStack = nullptr;
    App *s_app = nullptr;
    bool s_appConstructionInProgress = false;

    // Manual cap target for each preset, in seconds-per-frame. 0 means
    // "no manual cap" (VSync preset — Window's vsync paces it instead).
    float targetFrameSecondsForPreset(FrameRatePreset preset)
    {
        switch (preset)
        {
        case FrameRatePreset::Fps30:
            return 1.0f / 30.0f;
        case FrameRatePreset::Fps60:
            return 1.0f / 60.0f;
        case FrameRatePreset::Fps120:
            return 1.0f / 120.0f;
        case FrameRatePreset::VSync:
            return 0.0f;
        }
        return 1.0f / 60.0f;
    }

    // Manual FPS presets disable vsync (a software limiter + hardware vsync
    // fighting each other causes stutter); the VSync preset enables it and
    // leaves presentation pacing entirely to the display.
    VSyncMode vsyncModeForPreset(FrameRatePreset preset)
    {
        return preset == FrameRatePreset::VSync ? VSyncMode::Enabled : VSyncMode::Disabled;
    }

    const char *frameRatePresetName(FrameRatePreset preset)
    {
        switch (preset)
        {
        case FrameRatePreset::Fps30:
            return "30 FPS";
        case FrameRatePreset::Fps60:
            return "60 FPS";
        case FrameRatePreset::Fps120:
            return "120 FPS";
        case FrameRatePreset::VSync:
            return "VSync";
        }
        return "unknown";
    }

#ifdef _DEBUG
    struct LoggedKey
    {
        KeyCode code;
        const char *name;
    };

    constexpr LoggedKey kLoggedKeys[] = {
        {KeyCode::Up, "Up"},
        {KeyCode::Down, "Down"},
        {KeyCode::Left, "Left"},
        {KeyCode::Right, "Right"},
        {KeyCode::W, "W"},
        {KeyCode::A, "A"},
        {KeyCode::S, "S"},
        {KeyCode::D, "D"},
        {KeyCode::Q, "Q"},
        {KeyCode::E, "E"},
        {KeyCode::Accept, "Accept"},
        {KeyCode::Back, "Back"},
        {KeyCode::Pause, "Pause"},
        {KeyCode::Advance, "Advance"},
        {KeyCode::CameraPanUp, "CameraPanUp"},
        {KeyCode::CameraPanDown, "CameraPanDown"},
        {KeyCode::CameraPanLeft, "CameraPanLeft"},
        {KeyCode::CameraPanRight, "CameraPanRight"},
        {KeyCode::CameraZoomIn, "CameraZoomIn"},
        {KeyCode::CameraZoomOut, "CameraZoomOut"},
        {KeyCode::CameraReset, "CameraReset"},
        {KeyCode::DebugToggle, "DebugToggle"},
    };
#endif
}

// [x]: 1. SDL_Init(VIDEO | GAMEPAD). 2. Construct Window (which owns Renderer),
//      with vsync derived from the requested frame-rate preset.
//      3. Construct SceneStack and push initial scene. Input is a singleton
//         accessed via Input::instance() in processEvents() — App owns no
//         Input pointer.
App::App(const char *title, int width, int height, SceneFactory initialSceneFactory,
         float fixedStepSeconds, FrameRatePreset frameRatePreset, WindowConfigFactory windowConfigFactory)
    : m_fixedStep(fixedStepSeconds), m_frameRatePreset(frameRatePreset), m_targetFrameSeconds(targetFrameSecondsForPreset(frameRatePreset))
{
    if (!std::isfinite(m_fixedStep) || m_fixedStep <= 0.0f)
        throw std::invalid_argument("App fixed timestep must be finite and greater than zero");

    if (s_app != nullptr || s_appConstructionInProgress)
        throw std::logic_error("Only one App instance may be active at a time");

    s_appConstructionInProgress = true;
    bool sdlInitialized = false;
    bool ttfInitialized = false;

    try
    {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
            throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
        sdlInitialized = true;

        if (!TTF_Init())
            throw std::runtime_error(std::string("TTF_Init failed: ") + SDL_GetError());
        ttfInitialized = true;

        // SDL video is guaranteed live at this point, so it's now safe for game
        // code to query desktop/display info (e.g. native monitor resolution
        // via SettingsManager) when building its startup config.
        const WindowStartupConfig windowConfig = windowConfigFactory ? windowConfigFactory() : WindowStartupConfig{};

        const int startWidth = windowConfig.width > 0 ? windowConfig.width : width;
        const int startHeight = windowConfig.height > 0 ? windowConfig.height : height;

        m_window = std::make_unique<Window>(title, startWidth, startHeight, vsyncModeForPreset(frameRatePreset));
        s_window = m_window.get();
        s_renderer = &m_window->getRenderer();

        if (windowConfig.borderless)
            m_window->setBorderless(true);

        m_window->show();

        // Establish the logical (design-resolution) canvas once, globally, so
        // every state's rendering scales/letterboxes correctly regardless of
        // the actual window size — not just inside BattleState.
        s_renderer->setLogicalPresentation(width, height, Renderer::PresentationMode::Letterbox);

        m_sceneStack = std::make_unique<StateMachine<Scene>>();
        s_sceneStack = m_sceneStack.get();
        s_app = this;

        if (initialSceneFactory)
        {
            std::unique_ptr<Scene> initialScene = initialSceneFactory();
            if (!initialScene)
                throw std::runtime_error("Initial scene factory returned a null scene");
            m_sceneStack->push(std::move(initialScene));
        }

        s_appConstructionInProgress = false;
    }
    catch (...)
    {
        m_sceneStack.reset();
        s_sceneStack = nullptr;
        if (ttfInitialized)
            FontManager::instance().clear();
        s_renderer = nullptr;
        s_window = nullptr;
        m_window.reset();
        s_app = nullptr;
        if (ttfInitialized)
            TTF_Quit();
        if (sdlInitialized)
            SDL_Quit();
        s_appConstructionInProgress = false;
        throw;
    }
}

App::~App()
{
    m_sceneStack.reset();
    s_sceneStack = nullptr;
    FontManager::instance().clear();
    s_renderer = nullptr;
    s_window = nullptr;
    m_window.reset();
    s_app = nullptr;
    s_appConstructionInProgress = false;
    TTF_Quit();
    SDL_Quit();
}

Renderer *App::getRenderer() noexcept
{
    return s_renderer;
}

Window *App::getWindow() noexcept
{
    return s_window;
}

StateMachine<Scene> *App::getSceneStack() noexcept
{
    return s_sceneStack;
}

App *App::getInstance() noexcept
{
    return s_app;
}

void App::requestQuit() noexcept
{
    if (s_app)
        s_app->m_running = false;
}

// [x]: Native error dialog, no App instance required.
void App::showErrorDialog(const char *title, const char *message)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message, nullptr);
}

void App::setFrameRatePreset(FrameRatePreset preset)
{
    m_frameRatePreset = preset;
    m_targetFrameSeconds = targetFrameSecondsForPreset(preset);
    if (m_window)
    {
        m_window->setVSync(vsyncModeForPreset(preset));
    }
    LOG_INFO("App", "Frame rate preset changed to %s", frameRatePresetName(preset));
}

// [x]: Fixed-timestep accumulator loop. Frame clear/present go through
//      Window's Renderer instead of raw SDL_Renderer calls. After present(),
//      a manual frame limiter (SDL_GetTicksNS/SDL_DelayNS) caps the loop to
//      m_targetFrameSeconds when set; for the VSync preset
//      (m_targetFrameSeconds == 0) this is skipped and Window's vsync paces
//      presentation instead.
void App::run()
{
    Renderer &renderer = m_window->getRenderer();
    unsigned long long frame = 0;

    LOG_INFO("App", "Entering main loop (fixed step = %.4f, render preset = %s)",
             m_fixedStep, frameRatePresetName(m_frameRatePreset));

    float accumulator = 0.0f;
    m_timer.start();

    while (m_running)
    {
        LOG_SET_FRAME(frame);

        const Uint64 frameStartNs = SDL_GetTicksNS();

        float deltaTime = m_timer.tick();
        accumulator += deltaTime;

        // 1. Collect OS inputs and write them into the snapshot arrays
        processEvents();

        // 2. Fixed timestep loop: For simulation, physics, and gameplay updates only.
        unsigned int fixedUpdates = 0;
        while (accumulator >= m_fixedStep && fixedUpdates < kMaxFixedUpdatesPerFrame)
        {
            update(m_fixedStep);
            accumulator -= m_fixedStep;
            ++fixedUpdates;
        }
        if (fixedUpdates == kMaxFixedUpdatesPerFrame && accumulator >= m_fixedStep)
            accumulator = std::fmod(accumulator, m_fixedStep);

        // 3. Render pass
        float alpha = accumulator / m_fixedStep;

        renderer.clear(Color::black());
        render(alpha);
        renderer.present();

        // 4. Manual frame cap. Skipped for the VSync preset, where Window's
        //    vsync (set in the constructor / setFrameRatePreset) already
        //    paces the present() call above.
        if (m_targetFrameSeconds > 0.0f)
        {
            const Uint64 elapsedNs = SDL_GetTicksNS() - frameStartNs;
            const Uint64 targetNs = static_cast<Uint64>(m_targetFrameSeconds * 1'000'000'000.0f);
            if (elapsedNs < targetNs)
            {
                SDL_DelayNS(targetNs - elapsedNs);
            }
        }

        ++frame;
    }
}

void App::processEvents()
{
    Input &input = Input::instance();

    // 1. Poll OS events first. This is the single frame-input entry point —
    //    pollEvents() refreshes the current/previous key-state snapshots.
    if (!input.pollEvents())
    {
        m_running = false;
        return;
    }

    // 2. Logging and System checks:
    // Perform these BEFORE we pass input to the SceneStack.

#ifdef _DEBUG
    for (const auto &key : kLoggedKeys)
    {
        if (input.isKeyPressed(key.code))
        {
            LOG_INFO("Input", "Key pressed: %s (state=%s)", key.name,
                     m_sceneStack ? m_sceneStack->currentStateDebugName() : "<no-scene-stack>");
        }
    }
#endif

    // QUIT GAME
    // if (input.isKeyPressed(KeyCode::Back))
    // {
    //     LOG_INFO("Input", "Back pressed (Escape) -> exiting app");
    //     m_running = false;
    // }

    // 3. LAST: Route input to the active scene.
    // Regression guard: this single call must remain the only path from
    // the main loop to the scene’s handleInput() (and ultimately to
    // MenuPanel::handleInput()). Bypassing it breaks all menu navigation.
    if (m_sceneStack)
    {
        m_sceneStack->handleInput();
    }
}

void App::update(float dt)
{
    if (m_sceneStack)
        m_sceneStack->update(dt);
}

void App::render(float alpha)
{
    if (m_sceneStack)
        m_sceneStack->render(alpha);
}