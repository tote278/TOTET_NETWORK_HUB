idf_component_register(SRCS "hub_security.c" "password_kdf.c" INCLUDE_DIRS "include"
  REQUIRES config_manager esp_timer esp_hw_support mbedtls)

