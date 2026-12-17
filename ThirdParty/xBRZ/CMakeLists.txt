# xBRZ 1.8 (GPL 3, by Zenju): the picture filter that redraws the pixels'
# curves and slopes smooth. Ours, not xBRZ's: how this project builds it.

add_library(xBRZ STATIC xbrz.cpp)
target_include_directories(xBRZ PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    # its own warnings: a Latin-1 letter in a comment, C++20's [[likely]]
    target_compile_options(xBRZ PRIVATE /wd4828 /wd5051)
    # Optimized also in Debug (only this folder's flags): unoptimized, one
    # picture took 45 ms, too slow to play a debug build with the filter
    foreach(flag /Od /Ob0 /RTC1)
        string(REPLACE "${flag}" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    endforeach()
    string(APPEND CMAKE_CXX_FLAGS_DEBUG " /O2")
endif()
