idf_component_register(
    SRCS "app_main.cpp"
    INCLUDE_DIRS "."
    REQUIRES board buildinfo colliders display dwarves esp_timer gfx settings sim space touch ui)
