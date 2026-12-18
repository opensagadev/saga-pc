cmake_minimum_required(VERSION 3.20)
project(saga_multiplayer_bootstrap LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The multiplayer bootstrap targets Windows only.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Configure this project with a 32-bit toolchain.")
endif()

add_library(saga_multiplayer SHARED
    src/bootstrap.cpp
    src/diagnostics.cpp
    src/executable_check.cpp
)

target_compile_features(saga_multiplayer PRIVATE cxx_std_17)
target_compile_definitions(saga_multiplayer PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(saga_multiplayer PRIVATE bcrypt)
set_target_properties(saga_multiplayer PROPERTIES
    OUTPUT_NAME "saga-multiplayer"
    CXX_EXTENSIONS OFF
)

configure_file(bindings.ini.example bindings.ini.example COPYONLY)
add_custom_command(TARGET saga_multiplayer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/bindings.ini.example"
        "$<TARGET_FILE_DIR:saga_multiplayer>/bindings.ini.example"
)
