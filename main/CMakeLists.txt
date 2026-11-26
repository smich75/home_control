idf_component_register(SRCS "main.cpp" "controlmodule.cpp" "wifitask.cpp"
                    INCLUDE_DIRS "." "./include"
                    REQUIRES mdns freertos littlefs)
