# Which device plays for which player (platform/pad/player_devices.cpp): C++20 with Lucent, apart from the
# game's C++11 platform layer.
add_library(sms_player_devices STATIC ${CMAKE_CURRENT_SOURCE_DIR}/platform/pad/player_devices.cpp)
target_compile_features(sms_player_devices PRIVATE cxx_std_20)
target_link_libraries(sms_player_devices PRIVATE lucent::lucent)
target_link_libraries(sms PRIVATE sms_player_devices)
