idf_component_register(
    SRCS "app_main.cpp"
    INCLUDE_DIRS "."
    REQUIRES aquarium board buildinfo colliders countryside display dwarves esp_timer gfx settings sim space touch
             ui)
