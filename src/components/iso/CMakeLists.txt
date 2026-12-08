# Isometric scenes' shared parts: projection, terrain, boxes and roofs,
# props, day and night. Hardware-free, so it also builds on the host for
# unit tests (src/test).
idf_component_register(
    SRCS "daylight.cpp" "draw.cpp"
    INCLUDE_DIRS "include"
    REQUIRES gfx)
