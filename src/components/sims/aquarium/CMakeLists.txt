idf_component_register(
    SRCS "aquarium.cpp"
    INCLUDE_DIRS "include"
    REQUIRES sim
    PRIV_REQUIRES gfx)

# Fish sprite sheets (tools/make_fish.py), two frames each.
foreach(fish tetra lemon ember clownfish goldfish puffer puffed prawn seahorse starfish lobster hermit shark)
    string(SUBSTRING "${fish}" 0 1 first)
    string(TOUPPER "${first}" first)
    string(SUBSTRING "${fish}" 1 -1 rest)
    cyd_add_sprite("fish/${fish}.png" "k${first}${rest}" FRAMES 2 MAX_COLOURS 12)
endforeach()
