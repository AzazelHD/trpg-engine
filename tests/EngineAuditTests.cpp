#include "engine/assets/HotReloadBus.h"
#include "engine/assets/FileWatcher.h"
#include "engine/core/App.h"
#include "engine/scene/Scene.h"
#include "engine/renderer/Camera.h"
#include "engine/statemachine/StateMachine.h"
#include "engine/ui/FocusGroup.h"
#include "engine/input/Input.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
    class ProbeFocusable final : public IFocusable
    {
    public:
        bool activate() const override
        {
            ++activationCount;
            return enabled;
        }

        void setSelected(bool value) override { selected = value; }
        bool isEnabled() const override { return enabled; }

        bool enabled = true;
        bool selected = false;
        mutable int activationCount = 0;
    };

    class ProbeScene final : public Scene
    {
    public:
        explicit ProbeScene(int &depth, int &maxDepth)
            : m_depth(depth), m_maxDepth(maxDepth)
        {
        }

        void onEnter() override
        {
            ++m_depth;
            m_maxDepth = std::max(m_maxDepth, m_depth);
            if (onEnterAction)
                onEnterAction();
            --m_depth;
        }

        void onExit() override {}
        void update(float) override
        {
            if (updateAction)
                updateAction();
        }
        void render(float) override
        {
            if (renderAction)
                renderAction();
        }

        std::function<void()> onEnterAction;
        std::function<void()> updateAction;
        std::function<void()> renderAction;

    private:
        int &m_depth;
        int &m_maxDepth;
    };

    bool cameraRoundTrip(float zoom, float renderScale)
    {
        Camera camera;
        camera.setTileSize(64, 32);
        camera.setMapSize(20, 12);
        camera.setOffset(Vec2f{37.f, 19.f});
        camera.setZoom(zoom);
        camera.setRenderScale(renderScale);
        const Vec2i tile{7, 4};
        return camera.screenToTile(camera.tileToScreen(tile)) == tile;
    }

    bool cameraRejectsInvalidInputs()
    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float infinity = std::numeric_limits<float>::infinity();
        Camera camera;
        camera.setZoom(1.75f);
        camera.setZoom(nan);
        if (camera.getZoom() != 1.75f)
            return false;
        camera.setZoom(infinity, Vec2f{10.f, 20.f});
        if (camera.getZoom() != 1.75f)
            return false;

        camera.setZoom(10.f);
        if (camera.getZoom() != 4.f)
            return false;
        camera.setZoom(0.f);
        if (camera.getZoom() != 0.25f)
            return false;

        camera.setRenderScale(2.f);
        camera.setRenderScale(nan);
        camera.setRenderScale(infinity);
        if (camera.getRenderScale() != 2.f)
            return false;
        camera.setRenderScale(0.f);
        if (camera.getRenderScale() != 0.0001f)
            return false;

        camera.setViewportSize(Vec2f{640.f, 480.f});
        camera.setViewportSize(Vec2f{nan, 320.f});
        camera.setViewportSize(Vec2f{640.f, -1.f});
        if (camera.getViewportSize() != Vec2f{640.f, 480.f})
            return false;

        camera.setOffset(Vec2f{12.f, 24.f});
        camera.setOffset(Vec2f{nan, 30.f});
        if (camera.getOffset() != Vec2f{12.f, 24.f})
            return false;

        camera.setMapBoundsTopExtra(8.f);
        camera.setMapBoundsTopExtra(nan);
        if (camera.getMapBoundsTopExtra() != 8.f ||
            camera.screenToTile(Vec2f{nan, 0.f}) != Vec2i{} ||
            camera.screenToTile(Vec2f{std::numeric_limits<float>::max(),
                                     std::numeric_limits<float>::max()}) != Vec2i{})
            return false;

        camera.setOffset(Vec2f{0.f, 0.f});
        camera.setZoom(4.f);
        camera.setRenderScale(std::numeric_limits<float>::max());
        return camera.screenToTile(Vec2f{1.f, 1.f}) == Vec2i{};
    }

    bool rotationRoundTrip()
    {
        Camera camera;
        camera.setMapSize(20, 12);
        camera.setRotation(Camera::Rotation::R270);
        const Vec2i tile{7, 4};
        return camera.unrotateTile(camera.rotateTile(tile)) == tile;
    }

    bool fractionalProjectionHonorsRotation()
    {
        Camera camera;
        camera.setTileSize(64, 32);
        camera.setMapSize(20, 12);
        camera.setRotation(Camera::Rotation::R90);
        const Vec2f fractional{7.0f, 4.0f};
        const Vec2i integral{7, 4};
        const Vec2f projected = camera.tileToScreen(fractional);
        const Vec2f expected = camera.tileToScreen(integral);
        return projected == expected;
    }

    bool transitionsRequestedFromOnEnterAreIterative()
    {
        StateMachine<Scene> machine;
        int depth = 0;
        int maxDepth = 0;
        auto root = std::make_unique<ProbeScene>(depth, maxDepth);
        auto middle = std::make_unique<ProbeScene>(depth, maxDepth);
        ProbeScene *rootPtr = root.get();
        ProbeScene *middlePtr = middle.get();

        middlePtr->onEnterAction = [&machine, &depth, &maxDepth]()
        {
            machine.push(std::make_unique<ProbeScene>(depth, maxDepth));
        };
        rootPtr->updateAction = [&machine, middleHolder = std::make_shared<std::unique_ptr<ProbeScene>>(std::move(middle))]()
        {
            machine.push(std::move(*middleHolder));
        };

        machine.push(std::move(root));
        machine.update(0.0f);
        return maxDepth == 1;
    }

    bool transitionsRequestedFromRenderAreDeferred()
    {
        StateMachine<Scene> machine;
        int depth = 0;
        int maxDepth = 0;
        bool enteredDuringRender = false;
        auto root = std::make_unique<ProbeScene>(depth, maxDepth);
        root->renderAction = [&machine, &depth, &maxDepth, &enteredDuringRender]()
        {
            enteredDuringRender = false;
            auto next = std::make_unique<ProbeScene>(depth, maxDepth);
            next->onEnterAction = [&enteredDuringRender]()
            {
                enteredDuringRender = true;
            };
            machine.push(std::move(next));
        };

        machine.push(std::move(root));
        machine.render(0.0f);
        return !enteredDuringRender && maxDepth == 1;
    }

    bool focusSkipsDisabledAndExpiredControls()
    {
        FocusGroup group;
        std::vector<ProbeFocusable> controls(2);
        group.reset(controls);
        controls[0].enabled = false;
        const bool activated = group.activateSelected();
        if (!activated || controls[1].activationCount != 1 || group.getSelectedIndex() != 1)
            return false;

        group.clear();
        auto transient = std::make_unique<ProbeFocusable>();
        group.resetFromPointers({transient.get()});
        transient.reset();
        return group.getSelectedIndex() == -1;
    }

    bool busDispatch()
    {
        HotReloadBus bus;
        std::vector<int> calls;
        const auto first = bus.subscribe([&](const HotReloadEvent &)
                                         {
                                             calls.push_back(1);
                                             return DispatchResult::Continue;
                                         });
        bus.subscribe([&](const HotReloadEvent &)
                      {
                          calls.push_back(2);
                          return DispatchResult::Stop;
                      });
        bus.subscribe([&](const HotReloadEvent &)
                      {
                          calls.push_back(3);
                          return DispatchResult::Continue;
                      });
        if (bus.publish({}) != DispatchResult::Stop || calls != std::vector<int>{1, 2})
            return false;
        calls.clear();
        return bus.unsubscribe(first) && bus.publish({}) == DispatchResult::Stop &&
               calls == std::vector<int>{2};
    }

    bool watcherWaitsForQuietPeriod()
    {
        const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto dir = std::filesystem::temp_directory_path() /
                         ("trpg-engine-audit-" + std::to_string(id));
        if (!std::filesystem::create_directory(dir))
            return false;
        const auto path = dir / "asset.txt";
        {
            std::ofstream file(path);
            file << "initial";
        }

        FileWatcher watcher(std::chrono::milliseconds{80});
        std::vector<FileWatcher::ChangeType> notifications;
        watcher.setChangeCallback([&](const std::filesystem::path &, FileWatcher::ChangeType type)
                                  { notifications.push_back(type); });
        watcher.watchFile(path);
        {
            std::ofstream file(path, std::ios::app);
            file << "-change";
        }
        watcher.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds{30});
        {
            std::ofstream file(path, std::ios::app);
            file << "-again";
        }
        watcher.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds{100});
        watcher.poll();
        std::filesystem::remove(path);
        std::filesystem::remove(dir);
        return notifications == std::vector<FileWatcher::ChangeType>{FileWatcher::ChangeType::Modified};
    }

    bool watcherCoalescesRemoveAndRecreate()
    {
        const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto dir = std::filesystem::temp_directory_path() /
                         ("trpg-engine-audit-recreate-" + std::to_string(id));
        if (!std::filesystem::create_directory(dir))
            return false;
        const auto path = dir / "asset.txt";
        {
            std::ofstream file(path);
            file << "initial";
        }

        FileWatcher watcher(std::chrono::milliseconds{80});
        std::vector<FileWatcher::ChangeType> notifications;
        watcher.setChangeCallback([&](const std::filesystem::path &, FileWatcher::ChangeType type)
                                  { notifications.push_back(type); });
        watcher.watchFile(path);
        std::filesystem::remove(path);
        watcher.poll();
        {
            std::ofstream file(path);
            file << "recreated";
        }
        watcher.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds{100});
        watcher.poll();
        std::filesystem::remove(path);
        std::filesystem::remove(dir);
        return notifications == std::vector<FileWatcher::ChangeType>{FileWatcher::ChangeType::Modified};
    }

    bool inputReleasesHeldStateOnFocusLoss()
    {
        if (!SDL_Init(SDL_INIT_EVENTS))
            return false;

        Input &input = Input::instance();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);

        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.scancode = SDL_SCANCODE_W;
        if (!SDL_PushEvent(&event))
        {
            SDL_Quit();
            return false;
        }

        event = {};
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button = SDL_BUTTON_LEFT;
        if (!SDL_PushEvent(&event))
        {
            SDL_Quit();
            return false;
        }

        event = {};
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button = SDL_BUTTON_MIDDLE;
        if (!SDL_PushEvent(&event) || !input.pollEvents())
        {
            SDL_Quit();
            return false;
        }

        if (!input.isKeyDown(KeyCode::W) || !input.isMouseButtonDown(SDL_BUTTON_LEFT) ||
            !input.isMouseButtonDown(SDL_BUTTON_MIDDLE))
        {
            SDL_Quit();
            return false;
        }

        event = {};
        event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        if (!SDL_PushEvent(&event) || !input.pollEvents())
        {
            SDL_Quit();
            return false;
        }

        const bool released = !input.isKeyDown(KeyCode::W) &&
                              input.isKeyReleased(KeyCode::W) &&
                              !input.isMouseButtonDown(SDL_BUTTON_LEFT) &&
                              !input.isMouseButtonDown(SDL_BUTTON_MIDDLE) &&
                              input.isMouseButtonReleased(SDL_BUTTON_LEFT) &&
                              input.isMouseButtonReleased(SDL_BUTTON_MIDDLE);
        SDL_Quit();
        return released;
    }

    bool appRejectsInvalidFixedStep()
    {
        try
        {
            App app("invalid fixed-step test", 640, 480, {}, 0.0f);
        }
        catch (const std::invalid_argument &)
        {
            return true;
        }
        catch (...)
        {
            return false;
        }
        return false;
    }
}

int main(int argc, char **argv)
{
    const std::string test = argc > 1 ? argv[1] : "baseline";
    bool passed = false;
    if (test == "baseline")
        passed = cameraRoundTrip(1.f, 1.f) && busDispatch();
    else if (test == "camera-zoom")
        passed = cameraRoundTrip(2.f, 1.f);
    else if (test == "camera-scale")
        passed = cameraRoundTrip(1.f, 2.f);
    else if (test == "camera-input-validation")
        passed = cameraRejectsInvalidInputs();
    else if (test == "rotation-270")
        passed = rotationRoundTrip();
    else if (test == "fractional-rotation")
        passed = fractionalProjectionHonorsRotation();
    else if (test == "scene-enter-transition")
        passed = transitionsRequestedFromOnEnterAreIterative();
    else if (test == "scene-render-transition")
        passed = transitionsRequestedFromRenderAreDeferred();
    else if (test == "focus-lifetime")
        passed = focusSkipsDisabledAndExpiredControls();
    else if (test == "watcher-debounce")
        passed = watcherWaitsForQuietPeriod();
    else if (test == "watcher-coalescing")
        passed = watcherCoalescesRemoveAndRecreate();
    else if (test == "input-focus-loss")
        passed = inputReleasesHeldStateOnFocusLoss();
    else if (test == "app-fixed-step-validation")
        passed = appRejectsInvalidFixedStep();
    else
    {
        std::cerr << "unknown audit test: " << test << '\n';
        return 2;
    }

    if (!passed)
        std::cerr << "audit test failed: " << test << '\n';
    return passed ? 0 : 1;
}
