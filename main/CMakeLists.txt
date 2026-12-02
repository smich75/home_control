idf_component_register(SRCS "temp_sensor.cpp" "main.cpp" "controlmodule.cpp" "wifitask.cpp"
                    INCLUDE_DIRS "." "./include"
                    REQUIRES mdns freertos littlefs nvs_flash esp_wifi)
