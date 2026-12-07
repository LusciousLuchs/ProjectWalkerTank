cmake_minimum_required(VERSION 3.16)
project(ProjectWalker VERSION 0.0.1 LANGUAGES C CXX)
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

file(GLOB CORE_SRC CONFIGURE_DEPENDS src/core/*.cpp)
file(GLOB APP_SRC  CONFIGURE_DEPENDS src/app/*.cpp)
file(GLOB UI_SRC   CONFIGURE_DEPENDS src/ui/*.cpp)

add_library(walker_core STATIC ${CORE_SRC})
target_include_directories(walker_core PUBLIC src/core ${TP}/json)

if(WALKER_BUILD_APP)
  add_library(raylib STATIC
    ${RL}/rcore.c ${RL}/rshapes.c ${RL}/rtextures.c ${RL}/rtext.c
    ${RL}/rmodels.c ${RL}/utils.c ${RL}/raudio.c ${RL}/rglfw.c)
  target_include_directories(raylib PUBLIC ${RL} PRIVATE ${RL}/external/glfw/include)
  target_compile_definitions(raylib PUBLIC PLATFORM_DESKTOP GRAPHICS_API_OPENGL_33 RL_DEFAULT_BATCH_BUFFER_ELEMENTS=12000)
  if(WIN32)
    target_link_libraries(raylib PUBLIC opengl32 gdi32 winmm)
  else()
    target_compile_definitions(raylib PRIVATE _GLFW_X11)
    target_compile_options(raylib PRIVATE "SHELL:-idirafter ${TP}/x11-fallback")
    target_link_libraries(raylib PUBLIC m dl pthread)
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

  add_library(walker_ui STATIC ${UI_SRC})
  target_link_libraries(walker_ui PUBLIC walker_app imgui)

  add_executable(walker src/main.cpp)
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

add_executable(walker_tests tests/core_tests.cpp)
target_link_libraries(walker_tests PRIVATE walker_core)
enable_testing()
add_test(NAME core COMMAND walker_tests)
add_executable(walker_balance tests/balance.cpp)
target_link_libraries(walker_balance PRIVATE walker_core)
