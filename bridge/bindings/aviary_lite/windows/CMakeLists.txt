# The Windows engine is not built here: aviary_dart's build hook bundles the
# prebuilt self-contained aviary_c.dll as a native code asset, and the Dart
# loader finds it next to the application. The plugin therefore bundles no
# library of its own.
cmake_minimum_required(VERSION 3.14)
project(aviary_lite_library VERSION 2.0.0 LANGUAGES CXX)
set(aviary_lite_bundled_libraries "" PARENT_SCOPE)
