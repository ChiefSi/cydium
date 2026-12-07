idf_component_register(
    SRCS "space.cpp"
    INCLUDE_DIRS "include"
    REQUIRES sim
    PRIV_REQUIRES gfx)

# Ship sprite sheets (tools/make_ships.py), two frames each.
foreach(ship dart shuttle hauler wedge saucer seedship cube explorer tramp)
    string(SUBSTRING "${ship}" 0 1 first)
    string(TOUPPER "${first}" first)
    string(SUBSTRING "${ship}" 1 -1 rest)
    cyd_add_sprite("ships/${ship}.png" "k${first}${rest}" FRAMES 2 MAX_COLOURS 12)
endforeach()
