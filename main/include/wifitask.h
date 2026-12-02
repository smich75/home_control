#ifndef __WIFITASK_H__
#define __WIFITASK_H__

#include <cstdint>
#include <cstring>
#include <freertos/FreeRTOS.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <message.h>


#define MAX_NETWORKS 8
#define MAX_RETRY_PER_AP 4

#define WIFI_MSG_TYPE_STATE_CHANGE   0

#define WIFI_FLAG_CONNECTED BIT0
#define WIFI_FLAG_DISCONNECTED BIT1

typedef struct {
    char *ssid;
    char *password;
} wifi_cred_t;

typedef struct {
    wifi_cred_t network_list[MAX_NETWORKS];
    int32_t     network_count=0;
    int32_t     current_network_index=0;
    int32_t     retry_count=0;
    SemaphoreHandle_t   sem;
    int32_t             status;
    TaskHandle_t        task;
    esp_netif_ip_info_t ip_info;
} wifitask_config_t;

extern "C" void wifi_start();

#endif