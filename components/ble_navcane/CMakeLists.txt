idf_component_register(
    SRCS "ble_navcane.c"
    INCLUDE_DIRS "."
    REQUIRES bt nvs_flash
)