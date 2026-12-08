cmake_minimum_required(VERSION 3.20)

project(TRPGEngine VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# =========================
# Dependencies (vcpkg)
# =========================
find_package(SDL3 CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)
find_package(SDL3_mixer CONFIG REQUIRED)
find_package(SDL3_ttf CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(tinyxml2 CONFIG REQUIRED)
find_package(ZLIB REQUIRED)

# =========================
# Engine library
# =========================
add_library(engine STATIC
    src/engine/animation/Animator.cpp
    src/engine/assets/FileWatcher.cpp
    src/engine/assets/HotReloadBus.cpp
    src/engine/core/App.cpp
    src/engine/core/Log.cpp
    src/engine/core/Timer.cpp
    src/engine/core/Window.cpp
    src/engine/data/TileMapData.cpp
    src/engine/data/TiledJsonLoader.cpp
    src/engine/input/Input.cpp
    src/engine/renderer/Font.cpp
    src/engine/renderer/FontManager.cpp
    src/engine/renderer/Camera.cpp
    src/engine/renderer/DebugRenderer.cpp
    src/engine/renderer/SpriteBatch.cpp
    src/engine/renderer/Texture.cpp
    src/engine/renderer/TileLayer.cpp
    src/engine/renderer/Renderer.cpp
    src/engine/effects/ScreenTransition.cpp
    src/engine/ui/Button.cpp
    src/engine/ui/MenuPanel.cpp
    src/engine/ui/Slider.cpp
    src/engine/ui/TextLabel.cpp
    src/engine/ui/ButtonControl.cpp
    src/engine/ui/SliderControl.cpp
    src/engine/ui/TextBlock.cpp
    src/engine/ui/TextWrap.cpp
    src/engine/ui/ValueControl.cpp
    )

add_library(TRPG::engine ALIAS engine)

# =========================
# Include dirs
# =========================

set_target_properties(engine PROPERTIES
    DEBUG_POSTFIX "d"
)

target_include_directories(engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# =========================
# Link libraries
# =========================
target_link_libraries(engine
    PUBLIC
        SDL3::SDL3
        SDL3_image::SDL3_image
    PRIVATE
        SDL3_mixer::SDL3_mixer
        SDL3_ttf::SDL3_ttf
        nlohmann_json::nlohmann_json
        tinyxml2::tinyxml2
        ZLIB::ZLIB
)

target_compile_features(engine PUBLIC cxx_std_20)

target_compile_options(engine PRIVATE /W4 /WX)

set_target_properties(engine PROPERTIES
    EXPORT_NAME engine
)

# =========================
# Install target
# =========================
install(TARGETS engine
    EXPORT TRPGEngineTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# =========================
# Export targets
# =========================
install(EXPORT TRPGEngineTargets
    NAMESPACE TRPG::
    FILE TRPGEngineTargets.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TRPGEngine
)

# Also export targets to the build tree so game DEV builds can consume
# TRPGEngine via find_package(TRPGEngine) without requiring install().
export(EXPORT TRPGEngineTargets
    NAMESPACE TRPG::
    FILE ${CMAKE_CURRENT_BINARY_DIR}/TRPGEngineTargets.cmake
)

# =========================
# Package config generation
# =========================
configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/TRPGEngineConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/TRPGEngineConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TRPGEngine
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/TRPGEngineConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

# =========================
# Install package files
# =========================
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/TRPGEngineConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/TRPGEngineConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TRPGEngine
)

# =========================
# Tests (only when the engine is the top-level project)
# =========================
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    enable_testing()
    add_executable(engine_tests tests/TiledJsonLoaderTests.cpp)
    target_link_libraries(engine_tests PRIVATE engine nlohmann_json::nlohmann_json)
    target_compile_features(engine_tests PRIVATE cxx_std_20)
    target_compile_options(engine_tests PRIVATE /W4 /WX)
    add_test(NAME engine_tests COMMAND engine_tests)
    add_executable(engine_audit_tests tests/EngineAuditTests.cpp)
    target_link_libraries(engine_audit_tests PRIVATE engine)
    target_compile_features(engine_audit_tests PRIVATE cxx_std_20)
    target_compile_options(engine_audit_tests PRIVATE /W4 /WX)
    add_test(NAME engine_audit_baseline COMMAND engine_audit_tests)
    add_test(NAME engine_audit_camera_zoom COMMAND engine_audit_tests camera-zoom)
    add_test(NAME engine_audit_camera_scale COMMAND engine_audit_tests camera-scale)
    add_test(NAME engine_audit_camera_input_validation COMMAND engine_audit_tests camera-input-validation)
    add_test(NAME engine_audit_rotation_270 COMMAND engine_audit_tests rotation-270)
    add_test(NAME engine_audit_fractional_rotation COMMAND engine_audit_tests fractional-rotation)
    add_test(NAME engine_audit_scene_enter_transition COMMAND engine_audit_tests scene-enter-transition)
    add_test(NAME engine_audit_scene_render_transition COMMAND engine_audit_tests scene-render-transition)
    add_test(NAME engine_audit_focus_lifetime COMMAND engine_audit_tests focus-lifetime)
    add_test(NAME engine_audit_watcher_debounce COMMAND engine_audit_tests watcher-debounce)
    add_test(NAME engine_audit_watcher_coalescing COMMAND engine_audit_tests watcher-coalescing)
    add_test(NAME engine_audit_input_focus_loss COMMAND engine_audit_tests input-focus-loss)
    add_test(NAME engine_audit_app_fixed_step_validation COMMAND engine_audit_tests app-fixed-step-validation)
endif()