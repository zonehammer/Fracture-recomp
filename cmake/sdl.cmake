# SDL2 (Xenia's submodule) for game controllers: PlayStation 4/5 (DualShock 4,
# DualSense) and others over HIDAPI, plus Xbox pads, with hot-plugging and rumble.
# Only the joystick side is used: no audio or rendering (the video subsystem is
# compiled, as SDL's Windows core needs it, but never started). Windows only; the
# runtime falls back to XInput if SDL is missing or fails to start.
# Xenia's SDL 2.24. (SDL 2.30, for the DualSense Edge, is on the list for later:
# FR_SDL_230=ON builds the copy tools/fetch_deps.py fetches. Each version gets its
# own build folder - a folder that held one version's generated headers breaks
# the other's build.)
option(FR_SDL_230 "Controllers through SDL 2.30 (thirdparty/SDL2)" OFF)
set(FR_SDL_DIR ${FR_ROOT}/thirdparty/xenia/third_party/SDL2)
set(FR_SDL_BIN ${CMAKE_BINARY_DIR}/thirdparty/SDL2-xenia)
if(FR_SDL_230 AND EXISTS ${FR_ROOT}/thirdparty/SDL2/CMakeLists.txt)
    set(FR_SDL_DIR ${FR_ROOT}/thirdparty/SDL2)
    set(FR_SDL_BIN ${CMAKE_BINARY_DIR}/thirdparty/SDL2-230)
endif()
if(WIN32 AND EXISTS ${FR_SDL_DIR}/CMakeLists.txt)
    foreach(opt SDL_SHARED SDL_TEST SDL2_DISABLE_INSTALL SDL2_DISABLE_UNINSTALL SDL2_DISABLE_SDL2MAIN
                SDL_TEST_LIBRARY SDL_TESTS SDL_INSTALL_TESTS
                SDL_AUDIO SDL_RENDER SDL_POWER SDL_FILESYSTEM SDL_LOCALE SDL_MISC
                SDL_OPENGL SDL_OPENGLES SDL_VULKAN SDL_DIRECTX SDL_WASAPI SDL_RENDER_D3D
                SDL_DISKAUDIO SDL_DUMMYAUDIO SDL_OFFSCREEN)
        set(value OFF)
        if(opt MATCHES "^SDL2_DISABLE")
            set(value ON)
        endif()
        set(${opt} ${value} CACHE BOOL "" FORCE)
    endforeach()
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_STATIC_PIC OFF CACHE BOOL "" FORCE)
    # SDL 2.24 asks for CMake 3.0; CMake 4 refuses anything below 3.5 unless told.
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    add_subdirectory(${FR_SDL_DIR} ${FR_SDL_BIN} EXCLUDE_FROM_ALL)
    set(FR_HAVE_SDL ON)
    message(STATUS "Controllers: SDL2 (PlayStation, Xbox and other pads)")
else()
    set(FR_HAVE_SDL OFF)
    message(STATUS "Controllers: XInput only (SDL2 not fetched)")
endif()
