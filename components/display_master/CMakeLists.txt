idf_component_register(SRCS "display_master.c" "../../shared/uart/totet_uart.c" "../../shared/uart/display_link.c" "../../shared/uart/iot_link.c"
  INCLUDE_DIRS "include" "../../shared/uart"
  REQUIRES esp_driver_uart esp_timer esp_hw_support json dns_service wifi_manager)
