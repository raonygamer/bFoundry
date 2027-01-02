cmake_minimum_required(VERSION 3.25)
project(BlackSymbols VERSION 1.0.0 LANGUAGES CXX)

add_library(BlackSymbols INTERFACE)
add_library(BLACK::Symbols ALIAS BlackSymbols)
target_compile_features(BlackSymbols INTERFACE cxx_std_17)
target_include_directories(BlackSymbols INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
