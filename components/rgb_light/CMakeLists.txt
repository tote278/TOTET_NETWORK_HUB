idf_component_register(SRCS "rgb_light.c" "rgb_model.c" "automation_model.c" INCLUDE_DIRS "include"
  REQUIRES esp_driver_ledc esp_driver_gpio esp_timer json display_master wifi_manager)
