cmake_minimum_required(VERSION 3.21)
project(idlescenes VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Quick QuickControls2 Widgets Network ShaderTools)
qt_standard_project_setup(REQUIRES 6.6)
qt_policy(SET QTP0004 NEW)

# Which system this is for: linux, or other (Qt alone: no idle start, no lock).
if(UNIX AND NOT APPLE)
  set(default linux)
else()
  set(default other)
endif()
set(PLATFORM ${default} CACHE STRING "linux or other")

# The worms' world, in Rust. No crates, so nothing is downloaded.
set(rust ${CMAKE_BINARY_DIR}/cargo)
set(worms_lib ${rust}/release/${CMAKE_STATIC_LIBRARY_PREFIX}worms_core${CMAKE_STATIC_LIBRARY_SUFFIX})
add_custom_target(worms_core COMMAND cargo build --release --offline --lib --target-dir ${rust}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/worms BYPRODUCTS ${worms_lib})

qt_add_executable(idlescenes WIN32 MACOSX_BUNDLE
  src/main.cpp src/app.h src/app.cpp src/runner.h src/runner.cpp src/level.h src/level.cpp
  src/shots.h src/shots.cpp src/platform.h src/platform_${PLATFORM}.cpp)
qt_add_qml_module(idlescenes URI IdleScenes VERSION 1.0 RESOURCE_PREFIX /qt/qml NO_CACHEGEN
  SOURCES src/worms_world.h src/worms_world.cpp src/worms_picture.h src/worms_picture.cpp
  QML_FILES qml/Settings.qml qml/Run.qml qml/Stage.qml
    qml/scenes/Snow.qml qml/scenes/Snowman.qml qml/scenes/Crystal.qml qml/scenes/Flag.qml
    qml/scenes/Rain.qml qml/scenes/Fish.qml qml/scenes/Shell.qml qml/scenes/Worms.qml qml/scenes/WormsPanel.qml
  RESOURCES pics/icon.svg pics/snow.jpg pics/rain.jpg pics/worms.jpg)
qt_add_shaders(idlescenes shaders PREFIX /qt/qml/IdleScenes OPTIMIZED FILES
  qml/shaders/frost.frag qml/shaders/snow.frag qml/shaders/wash.frag qml/shaders/water.frag qml/shaders/dirt.frag qml/shaders/tucked.frag)
qt_add_shaders(idlescenes shaders_vert BATCHABLE PREFIX /qt/qml/IdleScenes OPTIMIZED FILES qml/shaders/dirt.vert qml/shaders/tucked.vert)
target_include_directories(idlescenes PRIVATE src)
add_dependencies(idlescenes worms_core)
target_link_libraries(idlescenes PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::Network ${worms_lib})
set_target_properties(idlescenes PROPERTIES LINK_DEPENDS ${worms_lib})
if(WIN32)
  target_link_libraries(idlescenes PRIVATE ws2_32 userenv ntdll bcrypt)   # what Rust's std wants
endif()

if(PLATFORM STREQUAL "linux")
  find_package(Qt6 REQUIRED COMPONENTS DBus)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(WL REQUIRED IMPORTED_TARGET wayland-client)
  pkg_get_variable(protocols wayland-protocols pkgdatadir)
  find_program(scanner wayland-scanner REQUIRED)
  set(xml ${protocols}/staging/ext-idle-notify/ext-idle-notify-v1.xml)
  set(gen ${CMAKE_BINARY_DIR}/wl)
  file(MAKE_DIRECTORY ${gen})
  add_custom_command(OUTPUT ${gen}/ext-idle-notify-v1-client-protocol.h COMMAND ${scanner} client-header ${xml} ${gen}/ext-idle-notify-v1-client-protocol.h DEPENDS ${xml})
  add_custom_command(OUTPUT ${gen}/ext-idle-notify-v1.c COMMAND ${scanner} private-code ${xml} ${gen}/ext-idle-notify-v1.c DEPENDS ${xml})
  enable_language(C)
  target_sources(idlescenes PRIVATE ${gen}/ext-idle-notify-v1-client-protocol.h ${gen}/ext-idle-notify-v1.c)
  target_include_directories(idlescenes PRIVATE ${gen})
  target_link_libraries(idlescenes PRIVATE Qt6::DBus PkgConfig::WL)
  pkg_check_modules(XSS IMPORTED_TARGET xcb xcb-screensaver)
  if(XSS_FOUND)
    target_compile_definitions(idlescenes PRIVATE HAVE_XSS)
    target_link_libraries(idlescenes PRIVATE PkgConfig::XSS)
  endif()
  include(GNUInstallDirs)
  install(TARGETS idlescenes RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES pics/idlescenes.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES pics/icon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME idlescenes.svg)
endif()

enable_testing()
add_test(NAME level COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/unit/level.py $<TARGET_FILE:idlescenes>)
add_test(NAME worms COMMAND cargo test --release --offline --target-dir ${rust} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/worms)
