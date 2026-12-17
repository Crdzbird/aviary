cmake_minimum_required(VERSION 3.22.1)
project(aviary_jni CXX)

set(BINDINGS "${CMAKE_CURRENT_SOURCE_DIR}/../../../..")
file(GLOB API CONFIGURE_DEPENDS "${BINDINGS}/jvm/src/aviary/*.java")

# The table holds exactly the functions the Java API binds, in sorted order.
set(names)
foreach(source IN LISTS API)
  file(READ "${source}" text)
  string(REGEX MATCHALL "\"aviary_[a-z0-9_]+\"" found "${text}")
  list(APPEND names ${found})
endforeach()
list(REMOVE_DUPLICATES names)
list(SORT names)
list(TRANSFORM names REPLACE "\"(.+)\"" "AVIARY_FUNCTION(\\1)")
list(JOIN names "\n" table)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/functions.inc" CONTENT "${table}\n")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${API})

add_library(aviary_c SHARED IMPORTED)
set_target_properties(aviary_c PROPERTIES
  IMPORTED_LOCATION "${BINDINGS}/aviary/android/src/main/jniLibs/${ANDROID_ABI}/libaviary_c.so")

add_library(aviary_jni SHARED aviary_jni.cpp)
target_compile_features(aviary_jni PRIVATE cxx_std_20)
target_compile_options(aviary_jni PRIVATE
  -Wall -Wextra -Werror -Oz -fvisibility=hidden -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections)
target_include_directories(aviary_jni PRIVATE "${BINDINGS}/.." "${CMAKE_CURRENT_BINARY_DIR}")
target_link_options(aviary_jni PRIVATE
  -Wl,--gc-sections -Wl,--exclude-libs,ALL -Wl,-z,max-page-size=16384)
target_link_libraries(aviary_jni PRIVATE aviary_c)
