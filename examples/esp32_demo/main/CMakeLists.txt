idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "."
    REQUIRES esp_idf  # Links our registered Sensio component from platform/esp_idf
)