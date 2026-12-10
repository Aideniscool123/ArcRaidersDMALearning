cmake_minimum_required(VERSION 3.16)
project(ArcRaidersRadar LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /W3)
endif()

# NOTE: do not define WIN32_LEAN_AND_MEAN here - with this Windows SDK it
# removes NTSTATUS from <windows.h>, which vmmdll.h depends on.
add_compile_definitions(NOMINMAX)

# Dependencies
set(LIBS_DIR "${CMAKE_SOURCE_DIR}/libs")

# MemProcFS
set(MEMPROCFS_DIR "${LIBS_DIR}/MemProcFS")

# Unicorn
set(UNICORN_DIR "${LIBS_DIR}/unicorn")

# Dear ImGui
set(IMGUI_DIR "${LIBS_DIR}/imgui")

add_executable(ArcRaidersRadar
    src/main.cpp
    src/core/dma_handler.cpp
    src/core/emu.cpp
    src/core/makcu.cpp
    src/core/settings.cpp
    src/features/aimbot/aimbot.cpp
    src/features/esp/esp.cpp
    src/features/radar/radar.cpp
    src/features/ui/menu.cpp
    src/features/ui/overlay.cpp
    src/features/warnings/warnings.cpp

    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(ArcRaidersRadar PRIVATE
    src
    ${MEMPROCFS_DIR}
    ${UNICORN_DIR}/include
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_link_directories(ArcRaidersRadar PRIVATE
    ${MEMPROCFS_DIR}
    ${UNICORN_DIR}
)

# vmm.lib ships with MemProcFS, unicorn.lib with Unicorn.
# d3d11/dxgi/d3dcompiler back the ImGui DirectX 11 renderer.
target_link_libraries(ArcRaidersRadar PRIVATE
    vmm
    unicorn
    d3d11
    dxgi
    d3dcompiler
    windowscodecs
)

# Copy runtime DLLs next to the executable.
set(RUNTIME_DLLS
    "${MEMPROCFS_DIR}/vmm.dll"
    "${MEMPROCFS_DIR}/leechcore.dll"
    "${MEMPROCFS_DIR}/FTD3XX.dll"
    "${UNICORN_DIR}/unicorn.dll"
)

foreach(dll IN LISTS RUNTIME_DLLS)
    if(EXISTS "${dll}")
        add_custom_command(TARGET ArcRaidersRadar POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${dll}" "$<TARGET_FILE_DIR:ArcRaidersRadar>"
            COMMENT "Copying runtime dependency into the output directory")
    else()
        message(WARNING "Runtime DLL not found, skipping: ${dll}")
    endif()
endforeach()
