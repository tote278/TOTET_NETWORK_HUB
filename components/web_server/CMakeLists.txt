idf_component_register(SRCS "web_server.c" "${CMAKE_BINARY_DIR}/totet_web_assets.c" INCLUDE_DIRS "include"
  REQUIRES vision config_manager system_manager wifi_manager security dns_service display_master rgb_light esp_http_server esp_timer json mbedtls)
