cmake_minimum_required(VERSION 3.22)
project(adrenospoof CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(adrenospoof SHARED main.cpp)

find_library(log-lib log)
find_library(dl-lib dl)

target_link_libraries(adrenospoof ${log-lib} ${dl-lib})

# Keep symbols small; Zygisk entrypoint is exported via REGISTER_ZYGISK_MODULE macro
set_target_properties(adrenospoof PROPERTIES
    OUTPUT_NAME "adrenospoof"
)
