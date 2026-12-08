cmake_minimum_required(VERSION 3.16)
# ---- version: the one place to change it. Raising it and pushing publishes a release (.github/workflows/release.yml):
# a Windows installer and zip, and the Linux package. Every installed copy updates itself to it.
project(ProjectWalker VERSION 0.1.1 LANGUAGES C CXX)
set(WALKER_STAGE "alpha" CACHE STRING "Release stage: dev, alpha, beta, rc, or empty for a release")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(TP ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
set(RL ${TP}/raylib/src)

# Same layering as PolyGun: core (no graphics) -> app (raylib) -> ui (ImGui) -> main.
if(WIN32)
  set(WALKER_BUILD_APP ON)
else()
  option(WALKER_NATIVE_APP "Also build the app natively (X11)" OFF)
  set(WALKER_BUILD_APP ${WALKER_NATIVE_APP})
endif()

if(WALKER_STAGE)
  set(WALKER_VERSION "${PROJECT_VERSION}-${WALKER_STAGE}")
else()
  set(WALKER_VERSION "${PROJECT_VERSION}")
endif()
set(WALKER_BUILD "")
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
  execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                  OUTPUT_VARIABLE WALKER_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
configure_file(src/core/version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp @ONLY)
message(STATUS "Project Walker ${WALKER_VERSION} ${WALKER_BUILD}")

find_package(Threads REQUIRED)   # the updater checks on a background thread
file(GLOB CORE_SRC CONFIGURE_DEPENDS src/core/*.cpp)
file(GLOB APP_SRC  CONFIGURE_DEPENDS src/app/*.cpp)
file(GLOB UI_SRC   CONFIGURE_DEPENDS src/ui/*.cpp)

add_library(walker_core STATIC ${CORE_SRC})
set_target_properties(walker_core PROPERTIES POSITION_INDEPENDENT_CODE ON)   # (also linked into the Godot extension)
target_include_directories(walker_core PUBLIC src/core ${TP}/json ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(walker_core PUBLIC Threads::Threads)

if(WALKER_BUILD_APP)
  add_library(raylib STATIC
    ${RL}/rcore.c ${RL}/rshapes.c ${RL}/rtextures.c ${RL}/rtext.c
    ${RL}/rmodels.c ${RL}/utils.c ${RL}/raudio.c ${RL}/rglfw.c)
  target_include_directories(raylib PUBLIC ${RL} PRIVATE ${RL}/external/glfw/include)
  target_compile_definitions(raylib PUBLIC PLATFORM_DESKTOP GRAPHICS_API_OPENGL_33 RL_DEFAULT_BATCH_BUFFER_ELEMENTS=12000 RL_CULL_DISTANCE_NEAR=0.3 RL_CULL_DISTANCE_FAR=4000.0)
  if(WIN32)
    target_link_libraries(raylib PUBLIC opengl32 gdi32 winmm)
  else()
    target_compile_definitions(raylib PRIVATE _GLFW_X11)
    target_compile_options(raylib PRIVATE "SHELL:-idirafter ${TP}/x11-fallback")
    target_link_libraries(raylib PUBLIC m dl pthread)
  endif()

  # ---- the graphics engine (bgfx: Vulkan first, then Direct3D 12 on Windows, then OpenGL) underneath raylib, as in
  # PolyGun: raylib's drawing layer (rlgl) is replaced by src/gfx2/rlgl_bgfx.cpp and its window has no OpenGL context.
  # Fetched at configure time, pinned (FETCHCONTENT_SOURCE_DIR_BGFXCMAKE=<dir> uses a local copy). OFF builds plain
  # raylib OpenGL. Shaders: src/gfx2/shaders, compiled by tools/build_shaders.sh into the committed gen/ headers.
  option(WALKER_BGFX "Draw with bgfx (Vulkan); OFF builds raylib's own OpenGL renderer" ON)
  if(WALKER_BGFX)
    include(FetchContent)
    set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BGFX_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(BGFX_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(BGFX_INSTALL OFF CACHE BOOL "" FORCE)
    set(BGFX_WITH_WAYLAND OFF CACHE BOOL "" FORCE)   # (our window is X11)
    FetchContent_Declare(bgfxcmake
      GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
      GIT_TAG v1.172.9657-622
      GIT_SHALLOW TRUE
      GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(bgfxcmake)
    add_library(gfx2 STATIC src/gfx2/rlgl_bgfx.cpp)
    target_include_directories(gfx2 PRIVATE src/gfx2 ${RL} ${RL}/external/glfw/include)
    target_compile_definitions(gfx2 PRIVATE RL_DEFAULT_BATCH_BUFFER_ELEMENTS=12000 RL_CULL_DISTANCE_NEAR=0.3 RL_CULL_DISTANCE_FAR=4000.0)
    set_target_properties(gfx2 PROPERTIES CXX_STANDARD 20)   # (bx needs C++20; the game stays on C++17)
    target_link_libraries(gfx2 PRIVATE bgfx bx)
    if(NOT WIN32)
      target_compile_options(gfx2 PRIVATE "SHELL:-idirafter ${TP}/x11-fallback")
    endif()
    target_compile_definitions(raylib PUBLIC GUNSMITH_BGFX WALKER_BGFX)
    target_link_libraries(raylib PUBLIC gfx2)
  endif()

  add_library(imgui STATIC
    ${TP}/imgui/imgui.cpp ${TP}/imgui/imgui_draw.cpp ${TP}/imgui/imgui_tables.cpp
    ${TP}/imgui/imgui_widgets.cpp ${TP}/rlImGui/rlImGui.cpp)
  target_include_directories(imgui PUBLIC ${TP}/imgui ${TP}/rlImGui)
  target_link_libraries(imgui PUBLIC raylib)
  target_compile_definitions(imgui PUBLIC FONT_AWESOME_ICON_SIZE=13)

  add_library(walker_app STATIC ${APP_SRC})
  target_include_directories(walker_app PUBLIC src src/app src/ui)
  target_link_libraries(walker_app PUBLIC walker_core raylib imgui)
  if(WIN32)
    target_link_libraries(walker_app PUBLIC winhttp shell32)   # the updater; Documents and "open the folder"
  endif()

  add_library(walker_ui STATIC ${UI_SRC})
  target_link_libraries(walker_ui PUBLIC walker_app imgui)

  set(WALKER_EXTRA_SRC "")
  if(WIN32)   # the icon, and the version shown in the .exe's Properties > Details
    enable_language(RC)
    set(WALKER_RC_FLAGS 0x0L)
    if(WALKER_STAGE)
      set(WALKER_RC_FLAGS 0x2L)  # VS_FF_PRERELEASE
    endif()
    set(WALKER_ICON ${CMAKE_CURRENT_SOURCE_DIR}/assets/logo/walker.ico)
    configure_file(src/walker.rc.in ${CMAKE_CURRENT_BINARY_DIR}/generated/walker.rc @ONLY)
    set(WALKER_EXTRA_SRC ${CMAKE_CURRENT_BINARY_DIR}/generated/walker.rc)
  endif()
  add_executable(walker src/main.cpp ${WALKER_EXTRA_SRC})
  target_link_libraries(walker PRIVATE walker_ui walker_app walker_core imgui raylib)
  if(WIN32)
    set_target_properties(walker PROPERTIES WIN32_EXECUTABLE ON)
    if(MSVC)
      target_link_options(walker PRIVATE /ENTRY:mainCRTStartup)
    endif()
  endif()
  if(NOT MSVC)
    target_link_options(walker PRIVATE -static-libstdc++ -static-libgcc)
    if(WIN32)
      target_link_options(walker PRIVATE -static)
    endif()
  endif()
endif()

# ---- the Godot 4 port (the owner, Dec 2026): the rules and the walker models as a GDExtension for godot/
# (godot-cpp by FetchContent; FETCHCONTENT_SOURCE_DIR_GODOTCPP for a local copy). The library lands in godot/bin.
option(WALKER_GODOT "Build the Godot extension (godot/bin)" OFF)
if(WALKER_GODOT)
  include(FetchContent)
  set(GODOTCPP_API_VERSION "4.7" CACHE STRING "The Godot version the extension is built for")
  FetchContent_Declare(godotcpp GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git GIT_TAG 10.0.0-stable GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(godotcpp)
  file(GLOB GD_SRC CONFIGURE_DEPENDS gdext/*.cpp)
  add_library(walker_gd SHARED ${GD_SRC} src/app/draw3d.cpp src/app/mechgfx.cpp src/app/unitgfx.cpp)
  target_compile_definitions(walker_gd PRIVATE WALKER_G3_SINK)
  target_include_directories(walker_gd PRIVATE src/app gdext)
  target_link_libraries(walker_gd PRIVATE walker_core godot::cpp)
  if(WIN32)
    set(GD_PLATFORM windows)
  else()
    set(GD_PLATFORM linux)
  endif()
  set_target_properties(walker_gd PROPERTIES PREFIX "lib" OUTPUT_NAME "walker.${GD_PLATFORM}.x86_64"
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/godot/bin RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/godot/bin)
  if(NOT MSVC)
    target_link_options(walker_gd PRIVATE -static-libstdc++ -static-libgcc)
  endif()
endif()

add_executable(walker_tests tests/core_tests.cpp)
target_link_libraries(walker_tests PRIVATE walker_core)
enable_testing()
add_test(NAME core COMMAND walker_tests)
add_executable(walker_balance tests/balance.cpp)
target_link_libraries(walker_balance PRIVATE walker_core)
