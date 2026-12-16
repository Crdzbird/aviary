# Links the desktop engines against CipherBird's own CI output: the
# static archive (the C ABI with every dependency merged) that the pinned
# CipherBird release publishes for the target, and the cipherbird_c.h of the
# same release commit. Both are downloaded at configure time and checked
# against the SHA-256 in cmake/cipherbird_pin.cmake; any other content stops
# the configure step. Nothing is built from CipherBird sources and no copy
# made by hand is used.
#
# Inputs:
#   AVIARY_CIPHERBIRD_RELEASE  ON to use this path, the default for a desktop
#                              build that names no checkout or library.
#   AVIARY_CIPHERBIRD_MIRROR   optional base URL or directory holding the
#                              release assets under their asset names; the
#                              pinned hashes still decide what is accepted.
#   AVIARY_CIPHERBIRD_CACHE    optional directory that keeps the verified
#                              downloads between build directories.
# Sets CIPHERBIRD_C_INCLUDE_DIR, CIPHERBIRD_C_LIBRARY (with the system
# libraries the archive needs) and AVIARY_CIPHERBIRD_REVISION.

include("${CMAKE_CURRENT_LIST_DIR}/cipherbird_pin.cmake")
if(AVIARY_CIPHERBIRD_TAG STREQUAL "pending" OR NOT AVIARY_CIPHERBIRD_COMMIT)
  message(FATAL_ERROR "aviary: cmake/cipherbird_pin.cmake names no CipherBird release yet. "
    "Pin the release that attaches the static desktop archives before building the "
    "Linux or Windows engine.")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
  set(_cb_slot "linux-x64")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  set(_cb_slot "linux-arm64")
elseif(WIN32 AND MINGW AND CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(_cb_slot "windows-x64-mingw")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  set(_cb_arch "${CMAKE_OSX_ARCHITECTURES}")
  if(NOT _cb_arch)
    set(_cb_arch "${CMAKE_SYSTEM_PROCESSOR}")
  endif()
  if(_cb_arch STREQUAL "arm64")
    set(_cb_slot "darwin-arm64")
  elseif(_cb_arch STREQUAL "x86_64")
    set(_cb_slot "darwin-x64")
  else()
    message(FATAL_ERROR "aviary: build one macOS architecture at a time, not '${_cb_arch}'.")
  endif()
else()
  message(FATAL_ERROR "aviary: CipherBird publishes no static archive for "
    "${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR} with this compiler. The release "
    "archives cover macOS arm64 and x64, Linux x64 and arm64, and Windows x64 with "
    "MinGW-w64 (MSYS2 UCRT64).")
endif()

set(_cb_asset "libcipherbird_c-${_cb_slot}.a")
set(_cb_sha "${AVIARY_CIPHERBIRD_SHA256_${_cb_slot}}")
if(NOT _cb_sha OR NOT AVIARY_CIPHERBIRD_HEADER_SHA256)
  message(FATAL_ERROR "aviary: cmake/cipherbird_pin.cmake pins no SHA-256 for ${_cb_asset}")
endif()

if(AVIARY_CIPHERBIRD_CACHE)
  set(_cb_dir "${AVIARY_CIPHERBIRD_CACHE}/${AVIARY_CIPHERBIRD_TAG}")
else()
  set(_cb_dir "${CMAKE_BINARY_DIR}/cipherbird/${AVIARY_CIPHERBIRD_TAG}")
endif()
set(_cb_base "https://github.com/Crdzbird/CipherBird/releases/download/${AVIARY_CIPHERBIRD_TAG}")
set(_cb_raw "https://raw.githubusercontent.com/Crdzbird/CipherBird/${AVIARY_CIPHERBIRD_COMMIT}")

# Puts the file named name into _cb_dir from url (or from the mirror) and
# refuses it unless its SHA-256 is sha.
function(_aviary_cipherbird_fetch name url sha)
  set(dest "${_cb_dir}/${name}")
  if(EXISTS "${dest}")
    file(SHA256 "${dest}" have)
    if(have STREQUAL sha)
      return()
    endif()
    file(REMOVE "${dest}")
  endif()
  if(AVIARY_CIPHERBIRD_MIRROR AND IS_DIRECTORY "${AVIARY_CIPHERBIRD_MIRROR}")
    configure_file("${AVIARY_CIPHERBIRD_MIRROR}/${name}" "${dest}.part" COPYONLY)
  else()
    if(AVIARY_CIPHERBIRD_MIRROR)
      set(url "${AVIARY_CIPHERBIRD_MIRROR}/${name}")
    endif()
    file(DOWNLOAD "${url}" "${dest}.part" STATUS status TLS_VERIFY ON)
    list(GET status 0 code)
    if(NOT code EQUAL 0)
      file(REMOVE "${dest}.part")
      list(GET status 1 why)
      message(FATAL_ERROR "aviary: could not download ${url}: ${why}")
    endif()
  endif()
  file(SHA256 "${dest}.part" have)
  if(NOT have STREQUAL sha)
    file(REMOVE "${dest}.part")
    message(FATAL_ERROR "aviary: ${name} has SHA-256 ${have}, but cmake/cipherbird_pin.cmake "
      "pins ${sha} for CipherBird ${AVIARY_CIPHERBIRD_TAG}. Refusing it.")
  endif()
  file(RENAME "${dest}.part" "${dest}")
endfunction()

file(MAKE_DIRECTORY "${_cb_dir}")
_aviary_cipherbird_fetch("${_cb_asset}" "${_cb_base}/${_cb_asset}" "${_cb_sha}")
_aviary_cipherbird_fetch("cipherbird_c.h" "${_cb_raw}/bridge/cipherbird_c.h"
  "${AVIARY_CIPHERBIRD_HEADER_SHA256}")

set(CIPHERBIRD_C_INCLUDE_DIR "${_cb_dir}" CACHE PATH "cipherbird_c.h of the pinned release" FORCE)
set(_cb_archive "${_cb_dir}/${_cb_asset}")

# A sanitizer build instruments this project but not the released archive. Both
# carry std::vector code under the same weak symbols, the linker keeps one copy,
# and AddressSanitizer then reports container overflows that never happened. On
# Apple platforms the archive is first linked into one object that keeps its C++
# symbols to itself, so each side runs its own copy and the check stays on.
if(APPLE AND (AVIARY_SANITIZE OR AVIARY_SANITIZE_THREAD))
  set(_cb_isolated "${CMAKE_BINARY_DIR}/cipherbird_isolated.o")
  execute_process(
    COMMAND "${CMAKE_LINKER}" -r -arch "${_cb_arch}" -platform_version macos 12.0 12.0
      -exported_symbol "_cipherbird_*" -force_load "${_cb_archive}" -o "${_cb_isolated}"
    RESULT_VARIABLE _cb_rc ERROR_VARIABLE _cb_err)
  if(NOT _cb_rc EQUAL 0)
    message(FATAL_ERROR "aviary: could not isolate ${_cb_asset}: ${_cb_err}")
  endif()
  set(_cb_archive "${_cb_isolated}")
endif()
set(_cb_libs "${_cb_archive}")

if(WIN32)
  list(APPEND _cb_libs ws2_32 crypt32 advapi32 user32 bcrypt)
elseif(APPLE)
  list(APPEND _cb_libs "-framework Security" "-framework CoreFoundation")
endif()
set(CIPHERBIRD_C_LIBRARY "${_cb_libs}" CACHE STRING "Pinned CipherBird static archive" FORCE)
set(AVIARY_CIPHERBIRD_REVISION "${AVIARY_CIPHERBIRD_TAG}" CACHE STRING
  "CipherBird revision the engine reports" FORCE)
message(STATUS "aviary: cipherbird release   = ${AVIARY_CIPHERBIRD_TAG} ${_cb_asset} (SHA-256 checked)")
