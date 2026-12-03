cmake_minimum_required(VERSION 3.25)
project(@MOD_ID@ LANGUAGES CXX)

set(BLACKOUT_SDK "@BLACKOUT_SDK@" CACHE PATH "The mod-sdk folder beside BLACK.exe, or a Blackout Runtime checkout")
include("${BLACKOUT_SDK}/cmake/BlackoutSDK.cmake")

blackout_add_package(@MOD_ID@ src/Mod.cpp)
