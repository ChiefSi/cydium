# Host unit tests for the hardware-free code (gfx, touch mapping, sim and
# sims). Built and
# run in the container by `./build.sh --test`; uses Unity from ESP-IDF.
cmake_minimum_required(VERSION 3.16)
project(cydium_host_tests C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT DEFINED ENV{IDF_PATH})
    message(FATAL_ERROR "IDF_PATH is not set (Unity comes from ESP-IDF)")
endif()
set(unity_dir "$ENV{IDF_PATH}/components/unity/unity/src")
add_library(unity STATIC "${unity_dir}/unity.c")
target_include_directories(unity PUBLIC "${unity_dir}")

set(components "${CMAKE_CURRENT_LIST_DIR}/../components")
add_executable(host_tests
    test_main.cpp
    test_gfx.cpp
    test_touch_map.cpp
    test_sim.cpp
    test_dwarves.cpp
    test_colliders.cpp
    test_iso.cpp
    "${components}/gfx/font8x8.cpp"
    "${components}/gfx/layer.cpp"
    "${components}/iso/daylight.cpp"
    "${components}/iso/draw.cpp"
    "${components}/sim/events.cpp"
    "${components}/sim/manager.cpp"
    "${components}/sims/aquarium/aquarium.cpp"
    "${components}/sims/colliders/colliders.cpp"
    "${components}/sims/colliders/field.cpp"
    "${components}/sims/countryside/countryside.cpp"
    "${components}/sims/space/space.cpp"
    "${components}/sims/dwarves/art.cpp"
    "${components}/sims/dwarves/autopilot.cpp"
    "${components}/sims/dwarves/generator.cpp"
    "${components}/sims/dwarves/terrain.cpp"
    "${components}/sims/dwarves/dwarves.cpp"
    "${components}/sims/dwarves/world.cpp")
target_include_directories(host_tests PRIVATE
    "${components}/gfx/include"
    "${components}/iso/include"
    "${components}/touch/include"
    "${components}/sim/include"
    "${components}/sims/aquarium/include"
    "${components}/sims/colliders/include"
    "${components}/sims/countryside/include"
    "${components}/sims/space/include"
    "${components}/sims/dwarves/include")
target_compile_options(host_tests PRIVATE -Wall -Wextra -Werror)

# Sprites converted at build time, as cyd_add_sprite() does for the
# firmware: a test sheet (the pipeline end to end) and the scenes' sprites.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(png2sprite "${CMAKE_CURRENT_LIST_DIR}/../tools/png2sprite.py")
set(sprite_headers "")
function(host_sprite png name)
    get_filename_component(stem "${png}" NAME_WE)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/sprites/${stem}.h")
    add_custom_command(
        OUTPUT "${out}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/sprites"
        COMMAND "${Python3_EXECUTABLE}" "${png2sprite}" --name ${name} ${ARGN} "${png}" "${out}"
        DEPENDS "${png}" "${png2sprite}" "${CMAKE_CURRENT_LIST_DIR}/../tools/png2rgb565.py"
        VERBATIM)
    set(sprite_headers ${sprite_headers} "${out}" PARENT_SCOPE)
endfunction()
host_sprite("${CMAKE_CURRENT_LIST_DIR}/data/sprite_test.png" kSpriteTest --frame-width 4)
foreach(ship dart shuttle hauler wedge saucer seedship cube explorer tramp)
    string(SUBSTRING "${ship}" 0 1 first)
    string(TOUPPER "${first}" first)
    string(SUBSTRING "${ship}" 1 -1 rest)
    host_sprite("${components}/sims/space/ships/${ship}.png" "k${first}${rest}" --frames 2)
endforeach()
foreach(fish tetra lemon ember clownfish goldfish puffer puffed prawn seahorse starfish lobster hermit shark)
    string(SUBSTRING "${fish}" 0 1 first)
    string(TOUPPER "${first}" first)
    string(SUBSTRING "${fish}" 1 -1 rest)
    host_sprite("${components}/sims/aquarium/fish/${fish}.png" "k${first}${rest}" --frames 2)
endforeach()
add_custom_target(host_sprites DEPENDS ${sprite_headers})
add_dependencies(host_tests host_sprites)
target_include_directories(host_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(host_tests PRIVATE unity)

enable_testing()
add_test(NAME host_tests COMMAND host_tests)
add_test(NAME png2sprite
    COMMAND "${Python3_EXECUTABLE}" -m unittest -v test_png2sprite
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}")
add_test(NAME png2rgb565
    COMMAND "${Python3_EXECUTABLE}" -m unittest -v test_png2rgb565
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}")
