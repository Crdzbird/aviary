# The Windows engine is not built here: aviary_dart's build hook bundles a
# self-contained aviary_c.dll (CI built and pinned by SHA-256, or built from
# the sources in a checkout) as a native code asset, and the Dart loader
# finds it next to the application. The plugin therefore bundles no library
# of its own; see the package README, "Desktop: Linux and Windows".
cmake_minimum_required(VERSION 3.14)
project(aviary_library VERSION 1.1.1 LANGUAGES CXX)
set(aviary_bundled_libraries "" PARENT_SCOPE)
