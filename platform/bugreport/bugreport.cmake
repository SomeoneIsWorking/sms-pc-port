# The in-game bug report (platform/bugreport): Lucent's report folder, from the
# pinned lucent/ submodule. Built as C++20 apart from the game's C++11 platform
# layer; platform/pad/player_devices.cmake uses Lucent too.
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/lucent/CMakeLists.txt)
  message(FATAL_ERROR "lucent/ is not checked out: git submodule update --init lucent")
endif()
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/lucent ${CMAKE_BINARY_DIR}/lucent EXCLUDE_FROM_ALL)
add_library(sms_bug_report STATIC ${CMAKE_CURRENT_SOURCE_DIR}/platform/bugreport/bug_report.cpp)
target_compile_features(sms_bug_report PRIVATE cxx_std_20)
target_include_directories(sms_bug_report PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/platform ${SMS_PORT_SRC} ${SMS_PORT_SRC}/port_include)
target_link_libraries(sms_bug_report PRIVATE lucent::lucent)
target_link_libraries(sms PRIVATE sms_bug_report)
