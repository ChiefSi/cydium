# Included by every project that uses the gfx component: the sprite pipeline.
#
#   cyd_add_sprite(sprites/fish.png kFish [FRAMES 2 | FRAME_WIDTH 16] [MAX_COLOURS 32])
#
# called in a component's CMakeLists.txt after idf_component_register(),
# converts the PNG (relative to the component) at build time into
# sprites/<file name>.h, for `#include "sprites/fish.h"` (gfx::Sprite
# sprites::kFish). See src/tools/png2sprite.py.
set(CYD_PNG2SPRITE "${CMAKE_CURRENT_LIST_DIR}/../../tools/png2sprite.py")

function(cyd_add_sprite png name)
    cmake_parse_arguments(arg "" "FRAMES;FRAME_WIDTH;MAX_COLOURS" "" ${ARGN})
    if(CMAKE_BUILD_EARLY_EXPANSION)
        return()
    endif()
    if(NOT IS_ABSOLUTE "${png}")
        set(png "${COMPONENT_DIR}/${png}")
    endif()
    get_filename_component(stem "${png}" NAME_WE)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/sprites/${stem}.h")
    set(options --name "${name}")
    if(arg_FRAMES)
        list(APPEND options --frames ${arg_FRAMES})
    endif()
    if(arg_FRAME_WIDTH)
        list(APPEND options --frame-width ${arg_FRAME_WIDTH})
    endif()
    if(arg_MAX_COLOURS)
        list(APPEND options --max-colours ${arg_MAX_COLOURS})
    endif()
    idf_build_get_property(python PYTHON)
    add_custom_command(
        OUTPUT "${out}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/sprites"
        COMMAND "${python}" "${CYD_PNG2SPRITE}" ${options} "${png}" "${out}"
        DEPENDS "${png}" "${CYD_PNG2SPRITE}"
        COMMENT "Converting sprite ${png}"
        VERBATIM)
    add_custom_target(${COMPONENT_LIB}_sprite_${stem} DEPENDS "${out}")
    add_dependencies(${COMPONENT_LIB} ${COMPONENT_LIB}_sprite_${stem})
    target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endfunction()
