cmake_minimum_required(VERSION 3.25)
project(NightsRecomp LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
include(FetchContent)
add_subdirectory(tools/recomp)

# ---- host build of the recompiled game (macOS) ----
# Graphics and media libraries come prebuilt from the DiRT 3 port.
set(DIRT3 ${CMAKE_SOURCE_DIR}/../dirt3-recomp-src)
set(DEPS ${DIRT3}/build/deps/macos)
if(APPLE AND EXISTS ${DIRT3}/build/dxvk/macos)
  set(SDL3_DIR ${DEPS}/lib/cmake/SDL3)
  find_package(SDL3 REQUIRED CONFIG)
  find_package(Threads REQUIRED)

  file(STRINGS ${CMAKE_SOURCE_DIR}/generated/lift/sources.txt _gen)
  list(TRANSFORM _gen PREPEND ${CMAKE_SOURCE_DIR}/generated/lift/)
  add_library(nights_gen STATIC ${_gen})
  target_include_directories(nights_gen PRIVATE generated/lift/src runtime/include)
  target_compile_options(nights_gen PRIVATE -w -O1 -fno-strict-aliasing -frounding-math -ffp-contract=off)
  target_compile_definitions(nights_gen PRIVATE RECOMP_TSO=1)

  set(DXVK ${DIRT3}/build/dxvk/macos)
  set(DXVK_SRC ${DIRT3}/build/src/dxvk)
  file(GLOB SHIM_SRCS shims/*.cpp shims/*/*.cpp)
  file(GLOB RT_SRCS runtime/src/*.cpp)
  list(FILTER RT_SRCS EXCLUDE REGEX "profiler_(switch|ps5)")
  add_executable(nights platform/host.cpp platform/modules.cpp ${RT_SRCS} ${SHIM_SRCS})
  target_include_directories(nights PRIVATE runtime/include shims platform
    ${DXVK_SRC}/include/native/directx ${DXVK_SRC}/include/native/windows)
  target_compile_definitions(nights PRIVATE recomp_image_info=recomp_nights_image_info)
  target_compile_options(nights PRIVATE -O1 -Wno-deprecated-declarations)
  target_link_libraries(nights PRIVATE nights_gen ${DXVK}/src/d3d9/libdxvk_d3d9.a
    ${DIRT3}/build/moltenvk/macos/lib/libMoltenVK.a SDL3::SDL3-static Threads::Threads
    "-framework Metal" "-framework QuartzCore" "-framework IOSurface" "-framework Foundation"
    "-framework CoreGraphics" "-framework AppKit" "-framework IOKit")
  # DXVK resolves Vulkan and SDL's window functions from the process.
  foreach(sym vkGetInstanceProcAddr vkGetDeviceProcAddr
      SDL_GetClosestFullscreenDisplayMode SDL_GetCurrentDisplayMode SDL_GetDesktopDisplayMode SDL_GetDisplayBounds
      SDL_GetDisplayForWindow SDL_GetDisplayUsableBounds SDL_GetDisplays SDL_GetError SDL_GetFullscreenDisplayModes
      SDL_GetWindowFlags SDL_GetWindowSizeInPixels SDL_InitSubSystem SDL_IsMainThread SDL_QuitSubSystem
      SDL_RunOnMainThread SDL_SetWindowFullscreen SDL_SetWindowFullscreenMode SDL_SetWindowPosition SDL_SetWindowSize
      SDL_Vulkan_CreateSurface SDL_Vulkan_GetInstanceExtensions SDL_Vulkan_LoadLibrary SDL_free)
    target_link_options(nights PRIVATE "LINKER:-u,_${sym}")
  endforeach()
endif()
