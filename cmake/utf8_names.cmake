# sms_utf8_names(<target>): file names in a Windows program are UTF-8, so that C:\Users\Łukasz opens.
# The manifest is shared (github.com/SomeoneIsWorking/target-platform); tools/release passes its checkout.
include_guard(GLOBAL)
set(TARGET_PLATFORM_DIR "" CACHE PATH "target-platform checkout, for UTF-8 file names on Windows")

macro(sms_utf8_names target)
  if(WIN32 AND TARGET_PLATFORM_DIR)
    enable_language(RC)
    include(${TARGET_PLATFORM_DIR}/cmake/windows_utf8_manifest.cmake)
    target_platform_utf8_manifest(${target})
  endif()
endmacro()
