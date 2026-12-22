# Zstandard decompressor for RVZ images (platform/disc/rvz.cpp), built from the
# pinned zstd/ submodule: only lib/common and lib/decompress, without the
# x86-64 assembly so every target compiles the same C.
set(_zstd ${CMAKE_CURRENT_LIST_DIR}/../../zstd/lib)
if(NOT EXISTS ${_zstd}/zstd.h)
  message(FATAL_ERROR "zstd/ is not checked out: git submodule update --init zstd")
endif()
file(GLOB SMS_ZSTD_SOURCES ${_zstd}/common/*.c ${_zstd}/decompress/*.c)
add_library(sms_zstd STATIC ${SMS_ZSTD_SOURCES})
target_include_directories(sms_zstd PUBLIC ${_zstd})
target_compile_definitions(sms_zstd PRIVATE ZSTD_DISABLE_ASM=1 ZSTD_MULTITHREAD=0 ZSTD_LEGACY_SUPPORT=0)
