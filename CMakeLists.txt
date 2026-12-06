cmake_minimum_required(VERSION 3.20)
project(aim_dojo_native C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Werror)

set(OPENAL_ROOT ${CMAKE_SOURCE_DIR}/third_party/openal-soft)
find_library(OPENAL_LIB
    NAMES libOpenAL32.a OpenAL32
    PATHS ${OPENAL_ROOT}/build ${OPENAL_ROOT}/build/Release
    NO_DEFAULT_PATH)
if(NOT OPENAL_LIB)
    message(FATAL_ERROR "Static OpenAL Soft is missing. Build third_party/openal-soft first.")
endif()

function(add_spike target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${OPENAL_ROOT}/include)
    target_compile_definitions(${target} PRIVATE __USE_MINGW_ANSI_STDIO=1)
    # OpenAL Soft is C++. The static archive needs libstdc++ and the WASAPI imports.
    target_link_libraries(${target} PRIVATE
        ${OPENAL_LIB}
        stdc++
        pthread
        d3d11 dxgi d3dcompiler uuid ole32 oleaut32 winmm avrt user32 gdi32 shell32
        ksuser mmdevapi propsys cfgmgr32)
    target_link_options(${target} PRIVATE -static-libstdc++ -static-libgcc)
endfunction()

add_spike(present_demo src/present_demo.c src/present_d3d11.c src/clock_win.c)
add_spike(audio_demo src/audio_demo.c src/audio_al.c src/clock_win.c)
add_spike(taplog_test src/taplog_test.c src/taplog.c src/clock_win.c)
add_spike(aim_spike src/main.c src/present_d3d11.c src/audio_al.c src/taplog.c src/clock_win.c)
