# Links the Linux and Windows engines against CipherBird's own CI output: the
# static archive (the C ABI with every dependency merged) that the pinned
# CipherBird release publishes for the target, and the cipherbird_c.h of the
# same release commit. Both are downloaded at configure time and checked
# against the SHA-256 in cmake/cipherbird_pin.cmake; any other content stops
# the configure step. Nothing is built from CipherBird sources and no copy
# made by hand is used.
#
# Inputs:
#   AVIARY_CIPHERBIRD_RELEASE  ON to use this path (the desktop scripts, CI
#                              and the aviary_dart build hook set it).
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
else()
  message(FATAL_ERROR "aviary: CipherBird publishes no static archive for "
    "${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR} with this compiler. The release "
    "archives cover Linux x64, Linux arm64 and Windows x64 with MinGW-w64 (MSYS2 UCRT64).")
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
set(_cb_libs "${_cb_dir}/${_cb_asset}")

# CipherBird's Windows archive is compiled with its export macro on, so its
# C bridge object, cipherbird_c.o, carries a .drectve section of 357
# -export: directives, and any DLL that links it would export CipherBird's
# whole API next to Aviary's. Those directives are the only thing in that
# section of that member, so a copy of the checked archive with the section
# removed from that one member is linked instead; code and data are
# unchanged, and no other member is touched (OpenSSL's x86_64cpuid.obj keeps
# its -aligncomm directive). scripts/desktop/build_engine.sh checks that the
# engine exports no cipherbird_ symbol.
if(_cb_slot STREQUAL "windows-x64-mingw")
  set(_cb_private "${_cb_dir}/libcipherbird_c-windows-x64-mingw-private.a")
  set(_cb_work "${_cb_dir}/private-work")
  if(NOT EXISTS "${_cb_private}")
    if(NOT CMAKE_AR OR NOT CMAKE_OBJCOPY)
      message(FATAL_ERROR "aviary: ar and objcopy are needed to link CipherBird's Windows archive")
    endif()
    file(REMOVE_RECURSE "${_cb_work}")
    file(MAKE_DIRECTORY "${_cb_work}")
    configure_file("${_cb_dir}/${_cb_asset}" "${_cb_work}/lib.a" COPYONLY)
    execute_process(COMMAND "${CMAKE_AR}" t lib.a WORKING_DIRECTORY "${_cb_work}"
      OUTPUT_VARIABLE _cb_members RESULT_VARIABLE _cb_rc)
    string(REGEX MATCHALL "(^|\n)cipherbird_c\.o(\n|$)" _cb_bridge "${_cb_members}")
    list(LENGTH _cb_bridge _cb_bridges)
    if(NOT _cb_rc EQUAL 0 OR NOT _cb_bridges EQUAL 1)
      message(FATAL_ERROR "aviary: ${_cb_asset} does not hold exactly one cipherbird_c.o")
    endif()
    execute_process(COMMAND "${CMAKE_AR}" x lib.a cipherbird_c.o
      COMMAND_ERROR_IS_FATAL ANY WORKING_DIRECTORY "${_cb_work}")
    execute_process(COMMAND "${CMAKE_OBJCOPY}" --remove-section=.drectve cipherbird_c.o
      COMMAND_ERROR_IS_FATAL ANY WORKING_DIRECTORY "${_cb_work}")
    execute_process(COMMAND "${CMAKE_AR}" rs lib.a cipherbird_c.o
      COMMAND_ERROR_IS_FATAL ANY WORKING_DIRECTORY "${_cb_work}")
    file(RENAME "${_cb_work}/lib.a" "${_cb_private}")
    file(REMOVE_RECURSE "${_cb_work}")
  endif()
  set(_cb_libs "${_cb_private}")
endif()
if(WIN32)
  list(APPEND _cb_libs ws2_32 crypt32 advapi32 user32 bcrypt)
endif()
set(CIPHERBIRD_C_LIBRARY "${_cb_libs}" CACHE STRING "Pinned CipherBird static archive" FORCE)
set(AVIARY_CIPHERBIRD_REVISION "${AVIARY_CIPHERBIRD_TAG}" CACHE STRING
  "CipherBird revision the engine reports" FORCE)
message(STATUS "aviary: cipherbird release   = ${AVIARY_CIPHERBIRD_TAG} ${_cb_asset} (SHA-256 checked)")
