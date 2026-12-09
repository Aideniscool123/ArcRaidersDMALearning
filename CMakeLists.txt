cmake_minimum_required(VERSION 3.10)
project(ArcRaidersRadar)

set(CMAKE_CXX_STANDARD 17)

# Dependencies
set(LIBS_DIR "${CMAKE_SOURCE_DIR}/libs")

# MemProcFS
set(MEMPROCFS_DIR "${LIBS_DIR}/MemProcFS")
include_directories(${MEMPROCFS_DIR})
link_directories(${MEMPROCFS_DIR})

# Unicorn
set(UNICORN_DIR "${LIBS_DIR}/unicorn")
include_directories(${UNICORN_DIR}/include)
link_directories(${UNICORN_DIR})

include_directories(src)

add_executable(ArcRaidersRadar
    src/main.cpp
        src/core/emu.cpp
        src/features/radar/radar.cpp
        src/core/dma_handler.cpp
)

# Link libraries
target_link_libraries(ArcRaidersRadar vmm unicorn)

# Copy DLLs to output directory
add_custom_command(TARGET ArcRaidersRadar POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${MEMPROCFS_DIR}/vmm.dll"
    "${MEMPROCFS_DIR}/leechcore.dll"
    "${MEMPROCFS_DIR}/ftd3xx.dll"
    "${UNICORN_DIR}/unicorn.dll"
    $<TARGET_FILE_DIR:ArcRaidersRadar>
)
