# The HD movies' installer: C++20 with Lucent and self-update's download, apart from the C++11 platform layer.
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/self-update/CMakeLists.txt)
  message(FATAL_ERROR "self-update/ is not checked out: git submodule update --init self-update")
endif()
set(SELF_UPDATE_TRANSPORT_ONLY ON CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/self-update ${CMAKE_BINARY_DIR}/self-update EXCLUDE_FROM_ALL)
set(SMS_CUTSCENE_RELEASE ${CMAKE_CURRENT_SOURCE_DIR}/tools/media/cutscene-release.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SMS_CUTSCENE_RELEASE})
file(READ ${SMS_CUTSCENE_RELEASE} SMS_CUTSCENE_CATALOG)
configure_file(${CMAKE_CURRENT_LIST_DIR}/cutscene_catalog.h.in ${CMAKE_BINARY_DIR}/hd_movies/cutscene_catalog.h @ONLY)

add_library(sms_movie_installer STATIC ${CMAKE_CURRENT_LIST_DIR}/movie_installer.cpp
  ${CMAKE_CURRENT_LIST_DIR}/movie_patch.cpp)
target_compile_features(sms_movie_installer PUBLIC cxx_std_20)
target_compile_options(sms_movie_installer PRIVATE -Wall -Wextra)
target_include_directories(sms_movie_installer PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(sms_movie_installer PUBLIC lucent::lucent PRIVATE self_update::transport)

add_library(sms_hd_movies STATIC ${CMAKE_CURRENT_LIST_DIR}/hd_movie_rows.cpp)
target_include_directories(sms_hd_movies PRIVATE ${CMAKE_BINARY_DIR}/hd_movies ${CMAKE_CURRENT_SOURCE_DIR}/platform
  ${SMS_PORT_SRC} ${SMS_PORT_SRC}/port_include ${SMS_DECOMP_INCLUDE_DIRS})
target_compile_definitions(sms_hd_movies PRIVATE ${SMS_COMMON_DEFS})
target_link_libraries(sms_hd_movies PRIVATE sms_movie_installer)
target_link_libraries(sms PRIVATE sms_hd_movies)
