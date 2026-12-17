# An app whose device code runs in programs of its own: MultiProcess (the
# window) starts two DeviceModule programs and talks to them (ModuleProcess,
# ModuleHost: JSON-RPC over a named pipe or a Unix socket). Crash or hang a
# module from the window: the app goes on and starts it again.
#
# Windows:
#   cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH=<package folder>
#   cmake --build build --config Release
#   build\Release\MultiProcess.exe      (the module: build\Release\modules\DeviceModule.exe)
# Linux and macOS:
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<package folder>
#   cmake --build build
#   build/MultiProcess                   (macOS: open build/MultiProcess.app)
#
# Inside the package, CMAKE_PREFIX_PATH can be left out: the folder two levels
# up is searched too.
cmake_minimum_required(VERSION 3.20)
project(MultiProcess LANGUAGES CXX)

find_package(JWGUIEngine 1.0 REQUIRED
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_executable(MultiProcess Main.cpp)
target_link_libraries(MultiProcess PRIVATE JWGUIEngine::JWGUIEngine)
jwgui_configure_app(MultiProcess ICON MultiProcess.ico)

# The module: modules/DeviceModule next to the app.
add_executable(DeviceModule DeviceModule.cpp)
target_link_libraries(DeviceModule PRIVATE JWGUIEngine::JWGUIEngine)
jwgui_configure_module(DeviceModule APP MultiProcess ICON MultiProcess.ico)
