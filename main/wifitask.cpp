#include "wifitask.h"
#include <controlmodule.h>
#include <esp_log.h>
#include <nvs_flash.h>

static const char *TAG="WIFI_FSM";

void send_wifi_message(uint32_t type, uint32_t status)  {
    message msg={
        .id=WIFI_MSG_ID,
        .type=type,
        .wifi_msg={
            .status=status,
        },
    };
    xQueueSend(ControlModule::get()->get_msg_port(), &msg, 0);
}

static void connect_to_current_index(wifitask_config_t *cfg) {
    wifi_config_t wifi_config={0};
    strncpy((char *)wifi_config.sta.ssid, cfg->network_list[cfg->current_network_index].ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, cfg->network_list[cfg->current_network_index].password, sizeof(wifi_config.sta.password));
    
    wifi_config.sta.threshold.authmode = (strlen(cfg->network_list[cfg->current_network_index].password) == 0) 
                                         ? WIFI_AUTH_OPEN 
                                         : WIFI_AUTH_WPA2_PSK;

    ESP_LOGI(TAG, "Connessione a [%s] (Indice: %d)...", wifi_config.sta.ssid, cfg->current_network_index);
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    esp_wifi_connect();
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
    ControlModule *cm=ControlModule::get();
    wifitask_config_t   *cfg=&ControlModule::get()->wifitask_cfg;
    if (event_base==WIFI_EVENT&&event_id==WIFI_EVENT_STA_START) {
        connect_to_current_index(cfg);
    } 
    else if (event_base==WIFI_EVENT&&event_id==WIFI_EVENT_STA_DISCONNECTED) {
        uint32_t status=cm->get_wifi_status();
        if (status&WIFI_FLAG_CONNECTED) {
            status|=WIFI_FLAG_DISCONNECTED;
            status&=(~WIFI_FLAG_CONNECTED);
            cm->set_wifi_status(status);
            send_wifi_message(WIFI_MSG_TYPE_STATE_CHANGE, status);
        }

        if (cfg->retry_count<MAX_RETRY_PER_AP) {
            cfg->retry_count++;
            ESP_LOGW(TAG, "Disconnesso. Retry %d/%d su [%s]", cfg->retry_count, MAX_RETRY_PER_AP, cfg->network_list[cfg->current_network_index].ssid);
            esp_wifi_connect();
        } else {
            cfg->retry_count=0;
            cfg->current_network_index=(cfg->current_network_index+1)%cfg->network_count;
            ESP_LOGW(TAG, "Cambio rete -> passo all'indice %d", cfg->current_network_index);
            connect_to_current_index(cfg);
        }
    } 
    else if (event_base==IP_EVENT&&event_id==IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event=(ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Connesso! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        memcpy(&cfg->ip_info, &event->ip_info, sizeof(esp_netif_ip_info_t));
        ESP_LOGI(TAG, "IP memorizzato nella configurazione: " IPSTR, IP2STR(&cfg->ip_info.ip));
        cfg->retry_count=0;
        uint32_t status=cm->get_wifi_status();
        status|=WIFI_FLAG_CONNECTED;
        status&=(~WIFI_FLAG_DISCONNECTED);
        cm->set_wifi_status(status);
        send_wifi_message(WIFI_MSG_TYPE_STATE_CHANGE, status);
    }
}

void wifi_start() {
    esp_err_t ret=nvs_flash_init();
    if (ret==ESP_ERR_NVS_NO_FREE_PAGES||ret==ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        ret=nvs_flash_init();
    }
    ESP_LOGI(TAG, "Inizializzazione Netif e Event Loop...");
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    ESP_LOGI(TAG, "Avvio Driver Wi-Fi e registrazione handler...");
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
}

