# The Linux engine is not built here: aviary_dart's build hook bundles a
# self-contained libaviary_c.so (CI built and pinned by SHA-256, or built
# from the sources in a checkout; CipherBird linked in, its symbols kept
# private) as a native code asset, and the Dart loader finds it next to the
# application. The plugin therefore bundles no library of its own.
cmake_minimum_required(VERSION 3.13)
project(aviary_library VERSION 1.1.1 LANGUAGES CXX)
set(aviary_bundled_libraries "" PARENT_SCOPE)
