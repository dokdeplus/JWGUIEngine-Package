# An app that shows screens drawn by its modules: ModuleScreens (the window)
# starts two PanelModule programs; each builds its own screen with the
# engine's controls (ModuleScreen) and the app shows it in a UIModuleView,
# handing it the mouse, the keys and typed text. Steps that are the app's (a
# confirmation over the whole window, a sequence of its own) the module asks
# for, and the app answers (ModuleProcess::OnRequestAsync).
#
# Windows:
#   cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH=<package folder>
#   cmake --build build --config Release
#   build\Release\ModuleScreens.exe     (the module: build\Release\modules\PanelModule.exe)
# Linux and macOS:
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<package folder>
#   cmake --build build
#   build/ModuleScreens                  (macOS: open build/ModuleScreens.app)
#
# Inside the package, CMAKE_PREFIX_PATH can be left out: the folder two levels
# up is searched too.
cmake_minimum_required(VERSION 3.20)
project(ModuleScreens LANGUAGES CXX)

find_package(JWGUIEngine 1.0 REQUIRED
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_executable(ModuleScreens Main.cpp)
target_link_libraries(ModuleScreens PRIVATE JWGUIEngine::JWGUIEngine)
jwgui_configure_app(ModuleScreens ICON ModuleScreens.ico)

# The module with its screen: modules/PanelModule next to the app.
add_executable(PanelModule PanelModule.cpp)
target_link_libraries(PanelModule PRIVATE JWGUIEngine::JWGUIEngine)
jwgui_configure_module(PanelModule APP ModuleScreens ICON ModuleScreens.ico)
