cmake_minimum_required(VERSION 3.16)
project(crosspoint-emulator CXX C)

set(CMAKE_CXX_STANDARD 17)

# Crosspoint repo path (sibling by default)
if(NOT DEFINED CROSSPOINT_ROOT)
  set(CROSSPOINT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../Crosspoint")
endif()

# Optional: point to a local SDL2 install (e.g. from Downloads or built from source)
# Usage: cmake -DSDL2_ROOT=/path/to/SDL2-2.30.2 ..
if(DEFINED SDL2_ROOT)
  set(CMAKE_PREFIX_PATH "${SDL2_ROOT};${CMAKE_PREFIX_PATH}")
endif()

# Find SDL2: try config first, then pkg-config
set(SDL2_USE_PKGCONFIG OFF)
find_package(SDL2 QUIET)
if(NOT SDL2_FOUND)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(SDL2 sdl2)
    if(SDL2_FOUND)
      set(SDL2_USE_PKGCONFIG ON)
    endif()
  endif()
endif()
if(NOT SDL2_FOUND)
  message(FATAL_ERROR "SDL2 not found. Need SDL2 (not SDL3). Options:\n"
    "  - Install: brew install sdl2\n"
    "  - Or download SDL2 from https://github.com/libsdl-org/SDL/releases (choose a 2.x release),\n"
    "    extract it, build and install, then: cmake -DSDL2_ROOT=/path/to/SDL2-build ..")
endif()

# Pre-build: generate HTML headers if Crosspoint src exists
if(EXISTS "${CROSSPOINT_ROOT}/scripts/build_html.py")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "PYTHONPATH=" python3 "${CROSSPOINT_ROOT}/scripts/build_html.py"
    WORKING_DIRECTORY "${CROSSPOINT_ROOT}"
    OUTPUT_QUIET
  )
endif()

set(SIM_SOURCES
  sim/src/main_sim.cpp
  sim/src/sim_display.cpp
  sim/src/sim_gpio.cpp
  sim/src/sim_storage.cpp
  sim/src/sim_spi_bus.cpp
  sim/src/arduino_stub.cpp
  sim/src/esp_stub.cpp
  sim/src/battery_stub.cpp
  sim/src/wifi_stub.cpp
  sim/src/freertos_stub.cpp
  sim/src/mdns_stub.cpp
  sim/src/ota_updater_stub.cpp
  sim/src/http_downloader_stub.cpp
  sim/src/image_to_bmp.cpp
  sim/src/hal_display_extension.cpp
  sim/src/hal_power_manager_stub.cpp
  sim/src/hal_system_stub.cpp
  sim/src/sd_file_flush_extension.cpp
  sim/src/uzlib_checksums.c
)

# CrossPoint application sources (all src/*.cpp); exclude network impls we stub in sim.
file(GLOB_RECURSE CROSSPOINT_SRC "${CROSSPOINT_ROOT}/src/*.cpp")
list(FILTER CROSSPOINT_SRC EXCLUDE REGEX ".*/network/OtaUpdater\\.cpp$")
list(FILTER CROSSPOINT_SRC EXCLUDE REGEX ".*/network/HttpDownloader\\.cpp$")
list(FILTER CROSSPOINT_SRC EXCLUDE REGEX ".*/network/CrossPointWebServer\\.cpp$")
list(FILTER CROSSPOINT_SRC EXCLUDE REGEX ".*/network/WebDAVHandler\\.cpp$")

file(GLOB CROSSPOINT_LIB_CPP
  "${CROSSPOINT_ROOT}/lib/GfxRenderer/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Epub/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Epub/Epub/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Epub/Epub/*/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Epub/Epub/*/*/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Txt/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Xtc/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Xtc/Xtc/*.cpp"
  "${CROSSPOINT_ROOT}/lib/EpdFont/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Utf8/*.cpp"
  "${CROSSPOINT_ROOT}/lib/FsHelpers/*.cpp"
  "${CROSSPOINT_ROOT}/lib/ZipFile/*.cpp"
  "${CROSSPOINT_ROOT}/lib/InflateReader/*.cpp"
  "${CROSSPOINT_ROOT}/lib/uzlib/src/*.c"
  "${CROSSPOINT_ROOT}/lib/miniz/*.c"
  "${CROSSPOINT_ROOT}/lib/expat/*.c"
  "${CROSSPOINT_ROOT}/lib/JpegToBmpConverter/*.cpp"
  "${CROSSPOINT_ROOT}/lib/PngToBmpConverter/*.cpp"
  "${CROSSPOINT_ROOT}/lib/picojpeg/*.c"
  "${CROSSPOINT_ROOT}/lib/KOReaderSync/*.cpp"
  "${CROSSPOINT_ROOT}/lib/OpdsParser/*.cpp"
  "${CROSSPOINT_ROOT}/lib/OpdsParser/*/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Logging/*.cpp"
  "${CROSSPOINT_ROOT}/lib/I18n/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Serialization/*.cpp"
  "${CROSSPOINT_ROOT}/lib/Benchmark/*.cpp"
)
list(FILTER CROSSPOINT_LIB_CPP EXCLUDE REGEX ".*/hal/.*")

set(ARDUINO_JSON_ROOT "${CROSSPOINT_ROOT}/.pio/libdeps/default/ArduinoJson")
set(JPEGDEC_ROOT "${CROSSPOINT_ROOT}/.pio/libdeps/default/JPEGDEC")
set(PNGDEC_ROOT "${CROSSPOINT_ROOT}/.pio/libdeps/default/PNGdec")
if(EXISTS "${ARDUINO_JSON_ROOT}/src/ArduinoJson.h")
  file(GLOB ARDUINO_JSON_SOURCES "${ARDUINO_JSON_ROOT}/src/*.cpp")
  list(APPEND CROSSPOINT_LIB_CPP ${ARDUINO_JSON_SOURCES})
endif()
if(EXISTS "${JPEGDEC_ROOT}/src/JPEGDEC.cpp")
  list(APPEND CROSSPOINT_LIB_CPP "${JPEGDEC_ROOT}/src/JPEGDEC.cpp")
endif()
if(EXISTS "${PNGDEC_ROOT}/src/PNGdec.cpp")
  list(APPEND CROSSPOINT_LIB_CPP
    "${PNGDEC_ROOT}/src/PNGdec.cpp"
    "${PNGDEC_ROOT}/src/adler32.c"
    "${PNGDEC_ROOT}/src/crc32.c"
    "${PNGDEC_ROOT}/src/infback.c"
    "${PNGDEC_ROOT}/src/inffast.c"
    "${PNGDEC_ROOT}/src/inflate.c"
    "${PNGDEC_ROOT}/src/inftrees.c"
    "${PNGDEC_ROOT}/src/zutil.c"
  )
endif()

add_executable(crosspoint_emulator
  ${SIM_SOURCES}
  ${CROSSPOINT_SRC}
  ${CROSSPOINT_LIB_CPP}
)

target_include_directories(crosspoint_emulator PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
  ${CROSSPOINT_ROOT}/src
  ${CROSSPOINT_ROOT}/lib
  ${CROSSPOINT_ROOT}/lib/GfxRenderer
  ${CROSSPOINT_ROOT}/lib/Epub
  ${CROSSPOINT_ROOT}/lib/Txt
  ${CROSSPOINT_ROOT}/lib/Xtc
  ${CROSSPOINT_ROOT}/lib/EpdFont
  ${CROSSPOINT_ROOT}/lib/Utf8
  ${CROSSPOINT_ROOT}/lib/FsHelpers
  ${CROSSPOINT_ROOT}/lib/ZipFile
  ${CROSSPOINT_ROOT}/lib/InflateReader
  ${CROSSPOINT_ROOT}/lib/uzlib/src
  ${CROSSPOINT_ROOT}/lib/Serialization
  ${CROSSPOINT_ROOT}/lib/JpegToBmpConverter
  ${CROSSPOINT_ROOT}/lib/PngToBmpConverter
  ${CROSSPOINT_ROOT}/lib/KOReaderSync
  ${CROSSPOINT_ROOT}/lib/OpdsParser
  ${CROSSPOINT_ROOT}/lib/Logging
  ${CROSSPOINT_ROOT}/lib/I18n
  ${CROSSPOINT_ROOT}/lib/Benchmark
  ${CROSSPOINT_ROOT}/lib/miniz
  ${CROSSPOINT_ROOT}/lib/expat
  ${CROSSPOINT_ROOT}/lib/picojpeg
  ${CROSSPOINT_ROOT}/lib/Epub/Epub
  ${CROSSPOINT_ROOT}/lib/Epub/Epub/parsers
  ${CROSSPOINT_ROOT}/lib/Epub/Epub/hyphenation
)

set(SDFAT_INCLUDE_ROOT "${CROSSPOINT_ROOT}/.pio/libdeps/default/SdFat/src")
if(EXISTS "${SDFAT_INCLUDE_ROOT}/common/FsApiConstants.h")
  target_include_directories(crosspoint_emulator PRIVATE ${SDFAT_INCLUDE_ROOT})
endif()

if(EXISTS "${ARDUINO_JSON_ROOT}/src")
  target_include_directories(crosspoint_emulator PRIVATE ${ARDUINO_JSON_ROOT}/src)
endif()

if(EXISTS "${JPEGDEC_ROOT}/src/JPEGDEC.h")
  target_include_directories(crosspoint_emulator PRIVATE ${JPEGDEC_ROOT}/src)
endif()

if(EXISTS "${PNGDEC_ROOT}/src/PNGdec.h")
  target_include_directories(crosspoint_emulator PRIVATE ${PNGDEC_ROOT}/src)
endif()

if(SDL2_USE_PKGCONFIG)
  target_include_directories(crosspoint_emulator PRIVATE ${SDL2_INCLUDE_DIRS})
  target_link_libraries(crosspoint_emulator PRIVATE ${SDL2_LIBRARIES})
  target_link_directories(crosspoint_emulator PRIVATE ${SDL2_LIBRARY_DIRS})
else()
  target_link_libraries(crosspoint_emulator PRIVATE SDL2::SDL2)
endif()

target_compile_definitions(crosspoint_emulator PRIVATE
  CROSSPOINT_EMULATED=1
  PROGMEM=
  memcpy_P=memcpy
  RTC_NOINIT_ATTR=
  DRAM_ATTR=
  IRAM_ATTR=
  EINK_DISPLAY_SINGLE_BUFFER_MODE=1
  CROSSPOINT_VERSION="0.16.0-emu"
  MINIZ_NO_ZLIB_COMPATIBLE_NAMES=1
  DISABLE_FS_H_WARNING=1
  XML_GE=0
  XML_CONTEXT_BYTES=1024
  USE_UTF8_LONG_NAMES=1
)
