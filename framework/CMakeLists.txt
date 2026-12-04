# fw - game-agnostic SDL3 application framework (static library).
#
# Use from any CMake project that already provides the SDL3 targets:
#     add_subdirectory(path/to/framework fw)
#     target_link_libraries(my_app PRIVATE fw)
#
# Required targets : SDL3::SDL3
# Optional targets : SDL3_mixer::SDL3_mixer  (audio)       -> option FW_WITH_MIXER
#                    SDL3_image::SDL3_image  (PNG/JPG...)  -> option FW_WITH_IMAGE
#                    SDL3_ttf::SDL3_ttf      (TrueType)    -> option FW_WITH_TTF
# A disabled module compiles to harmless stubs, so examples that need no files run without them.
cmake_minimum_required(VERSION 3.22.1)
project(fw LANGUAGES CXX)

option(FW_WITH_MIXER "Build fw::Audio on SDL3_mixer" ON)
option(FW_WITH_IMAGE "Load images with SDL3_image"   ON)
option(FW_WITH_TTF   "Enable TrueType fonts (SDL3_ttf)" ON)

add_library(fw STATIC
        src/App.cpp
        src/Assets.cpp
        src/Audio.cpp
        src/ActionMap.cpp
        src/Camera.cpp
        src/Menu.cpp
        src/Particles.cpp
        src/PostProcessor.cpp
        src/VirtualControls.cpp
)
add_library(fw::fw ALIAS fw)

target_include_directories(fw PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(fw PUBLIC cxx_std_17)
set_target_properties(fw PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(fw PUBLIC SDL3::SDL3)

foreach(feature MIXER IMAGE TTF)
    if(FW_WITH_${feature})
        target_compile_definitions(fw PUBLIC FW_WITH_${feature}=1)
    else()
        target_compile_definitions(fw PUBLIC FW_WITH_${feature}=0)
    endif()
endforeach()
if(FW_WITH_MIXER)
    target_link_libraries(fw PUBLIC SDL3_mixer::SDL3_mixer)
endif()
if(FW_WITH_IMAGE)
    target_link_libraries(fw PUBLIC SDL3_image::SDL3_image)
endif()
if(FW_WITH_TTF)
    target_link_libraries(fw PUBLIC SDL3_ttf::SDL3_ttf)
endif()
if(ANDROID)
    target_link_libraries(fw PUBLIC log)
endif()
