idf_component_register(SRCS "wifi_manager.c" "wifi_recovery.c" "clock_sync_retry.c" INCLUDE_DIRS "include"
  REQUIRES config_manager system_manager esp_wifi esp_event esp_netif esp_timer esp_hw_support json)

if(TOTET_WIFI_PERF STREQUAL "min")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TOTET_WIFI_PERF_MIN=1)
elseif(TOTET_WIFI_PERF STREQUAL "none")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TOTET_WIFI_PERF_NONE=1)
endif()
