#ifndef CONTROLMODULE_H
#define CONTROLMODULE_H

#pragma once

#include <cstdint>
#include <freertos/FreeRTOS.h>
#include <message.h>
#include <wifitask.h>
#include <cJSON.h>

#define CM_CONNECTED    BIT0
#define CM_SERVICES_STARTED BIT1

typedef struct {
    size_t total;
    size_t used;
} littlefs_config_t;

class ControlModule {
public:

    void start();
    void initialize_hw();
    void initialize_mdns();
    void initialize_ntp();
    void find_shelly_devices(char *service, char *proto);
    void load_config();
    void set_wifi_status(uint32_t status);
    uint32_t get_wifi_status();
    void set_wifi_status_flags(uint32_t flags);
    void clear_wifi_status_flags(uint32_t flags);
    void service_wifi_msg(message *msg);

    QueueHandle_t   get_msg_port()  {   return msg_port;    }

//                                      Control Module Singleton
    static ControlModule *get() {
        if (!ptr)   {
            ptr=new ControlModule;
        }
        return ptr;
    }

    ~ControlModule();

//                                      PUBLIC STRUCTURES
    wifitask_config_t   wifitask_cfg;
    littlefs_config_t   littlefs_cfg;

private:
    ControlModule();
    void load_wifi_config();

//                                      Variables
    QueueHandle_t       msg_port={0};
    SemaphoreHandle_t   gui_sem={0};
    int32_t             gui_status={0};
    cJSON               *json_config_root=NULL;
    static ControlModule *ptr;
    uint32_t            status=0;
};

#endif
