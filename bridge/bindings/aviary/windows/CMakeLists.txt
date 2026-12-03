# The Windows engine is not built here: aviary_dart's build hook bundles a
# prebuilt self-contained aviary_c.dll from its native/windows-x64 directory
# as a native code asset, and the Dart loader finds it next to the
# application. The plugin therefore bundles no library of its own. No such
# DLL ships yet; see the package README.
cmake_minimum_required(VERSION 3.14)
project(aviary_library VERSION 1.1.1 LANGUAGES CXX)
set(aviary_bundled_libraries "" PARENT_SCOPE)
