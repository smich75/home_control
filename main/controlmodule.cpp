#include <controlmodule.h>
#include <esp_log.h>

static const char *TAG="controlmodule.cpp";

ControlModule *ControlModule::ptr=NULL;
static message serviced_msg;

ControlModule::ControlModule() {
    ESP_LOGI(TAG, "Control Module Initialization");
    msg_port=xQueueCreate(10, sizeof(message));
    gui_sem=xSemaphoreCreateMutex();
    wifi_sem=xSemaphoreCreateMutex();
    xTaskCreate(wifi_fsm, "WIFI", 4096, this, 5, &wifi_task);
}

void ControlModule::start() {
    while (1)   {
        if (xQueueReceive(msg_port, &serviced_msg, pdMS_TO_TICKS(10))==pdTRUE)  {
            switch (serviced_msg.type)  {
                default:
                break;
            }
        }
    }
}

ControlModule::~ControlModule() {
}