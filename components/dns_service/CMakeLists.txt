idf_component_register(SRCS "dns_service.c" "dns_policy.c" INCLUDE_DIRS "include"
  REQUIRES dns_core wifi_manager esp_timer esp_hw_support nvs_flash lwip json)

