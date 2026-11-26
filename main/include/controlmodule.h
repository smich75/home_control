#ifndef CONTROLMODULE_H
#define CONTROLMODULE_H

#pragma once

#include <freertos/FreeRTOS.h>
#include <message.h>
#include <wifitask.h>

class ControlModule {
public:

    void start();

    QueueHandle_t   get_msg_port()  {
        return msg_port;
    }
//                                      Control Module Singleton
    static ControlModule *get() {
        if (!ptr)   {
            ptr=new ControlModule;
        }
        return ptr;
    }
    ~ControlModule();

private:
    ControlModule();

//                                      Variables
    QueueHandle_t   msg_port;
    SemaphoreHandle_t   wifi_sem;
    int32_t             wifi_status;
    TaskHandle_t        wifi_task;
    SemaphoreHandle_t   gui_sem;
    int32_t             gui_status;
    static ControlModule *ptr;
};

#endif