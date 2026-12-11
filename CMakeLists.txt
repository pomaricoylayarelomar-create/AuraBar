cmake_minimum_required(VERSION 3.20)
project(AuraBar VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(AuraBar WIN32
    src/main.cpp
    src/Config.cpp
    src/SystemMonitor.cpp
    src/AudioEngine.cpp
    src/DeviceMonitor.cpp
    src/MediaManager.cpp
    src/Renderer.cpp
    src/SettingsWindow.cpp
    src/App.cpp
    src/resource.rc
)

target_compile_definitions(AuraBar PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
    NTDDI_VERSION=0x0A000008
)

if(MSVC)
    target_compile_options(AuraBar PRIVATE /O2 /utf-8 /EHsc /W3 /permissive-)
    target_link_options(AuraBar PRIVATE /SUBSYSTEM:WINDOWS)
elseif(MINGW)
    target_compile_options(AuraBar PRIVATE -O2 -Wall)
    target_link_options(AuraBar PRIVATE -municode -mwindows -static -static-libgcc -static-libstdc++)
endif()

target_link_libraries(AuraBar PRIVATE
    d3d11
    dxgi
    dxguid
    d2d1
    dwrite
    dcomp
    windowscodecs
    dwmapi
    shell32
    ole32
    iphlpapi
    avrt
    comctl32
    windowsapp
)
