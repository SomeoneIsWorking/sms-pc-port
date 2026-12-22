# sms-setup: the window that asks for the player's disc image. A program of its own, because its
# screen (shared/setup-ui) draws with SDL3 and the game links SDL2, whose symbols have the same names.
cmake_minimum_required(VERSION 3.19)
project(sms_setup LANGUAGES C CXX)

set(SETUP_UI_DIR "" CACHE PATH "setup-ui checkout (github.com/SomeoneIsWorking/setup-ui)")
if(NOT EXISTS "${SETUP_UI_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "SETUP_UI_DIR has no setup-ui checkout: ${SETUP_UI_DIR}")
endif()
find_package(SDL3 CONFIG REQUIRED)
add_subdirectory(${SETUP_UI_DIR} ${CMAKE_BINARY_DIR}/setup-ui EXCLUDE_FROM_ALL)

set(_root ${CMAKE_CURRENT_SOURCE_DIR}/..)
include(${_root}/cmake/product.cmake)
include(${_root}/platform/disc/zstd.cmake)
add_executable(sms-setup WIN32 setup_main.cpp disc_choice.cpp
  ${_root}/platform/disc/gcdisc.cpp ${_root}/platform/disc/rvz.cpp ${_root}/platform/paths/port_paths.cpp
  $<$<PLATFORM_ID:Windows>:${_root}/platform/port_host.cpp>)
target_compile_features(sms-setup PRIVATE cxx_std_20)
target_include_directories(sms-setup PRIVATE ${_root}/platform ${_root}/platform/disc ${_root}/platform/paths ${_root}/src ${CMAKE_BINARY_DIR}/product)
find_package(Threads REQUIRED)
target_link_libraries(sms-setup PRIVATE setup_ui::setup_ui sms_zstd Threads::Threads)
include(${_root}/cmake/utf8_names.cmake)
sms_utf8_names(sms-setup)
if(MINGW)
  target_link_options(sms-setup PRIVATE -static)
  target_link_libraries(sms-setup PRIVATE winpthread)
endif()
