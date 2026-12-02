#include <controlmodule.h>
#include <esp_log.h>
#include <nvs_flash.h>
#include <esp_littlefs.h>
#include <mdns.h>
#include <temp_sensor.h>
#include <time.h>
#include <sys/time.h>
#include <esp_netif_sntp.h>
#include <esp_sntp.h>
#include <bsp/esp32_p4_wifi6_touch_lcd_7b.h>

static const char *TAG="CONTROLMODULE.CPP";

static bsp_display_cfg_t disp_cfg={
    .lv_adapter_cfg=ESP_LV_ADAPTER_DEFAULT_CONFIG(),
    .rotation=ESP_LV_ADAPTER_ROTATE_180,
    .tear_avoid_mode=ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL,
    .touch_flags={
        .swap_xy=0,
        .mirror_x=1,
        .mirror_y=1,
    },
};

ControlModule *ControlModule::ptr=NULL;
static message serviced_msg;

void get_formatted_time(char *time_str, size_t max_len);

ControlModule::ControlModule() {
}

void ControlModule::start() {
    ESP_LOGI(TAG, "Control Module Initialization");
    initialize_hw();
    load_config();
    msg_port=xQueueCreate(64, sizeof(message));
    gui_sem=xSemaphoreCreateMutex();
    wifitask_cfg.sem=xSemaphoreCreateMutex();
    wifi_start();
    while (1)   {
        if (xQueueReceive(msg_port, &serviced_msg, pdMS_TO_TICKS(portMAX_DELAY))==pdTRUE)  {
            switch (serviced_msg.id)  {
                case WIFI_MSG_ID:
                    service_wifi_msg(&serviced_msg);
                break;
                case GUI_MSG_ID:
                break;
                default:
                break;
            }
        }
    }
}

void ControlModule::initialize_hw() {
    bsp_i2c_init();
    initialize_aht20();
    bsp_display_start_with_config(&disp_cfg);
    bsp_display_brightness_set(100);

    esp_vfs_littlefs_conf_t conf={
        .base_path="/littlefs",
        .partition_label="storage",
        .format_if_mount_failed=true,
        .dont_mount=false,
    };
    
    esp_err_t ret=esp_vfs_littlefs_register(&conf);
    if (ret!=ESP_OK) {
        ESP_LOGE(TAG, "Errore inizializzazione LittleFS (%s)", esp_err_to_name(ret));
        return;
    }
    ret=esp_littlefs_info(conf.partition_label, &littlefs_cfg.total, &littlefs_cfg.used);
    if (ret==ESP_OK) {
        ESP_LOGI(TAG, "Partizione: %u byte totali, %u usati", (unsigned)littlefs_cfg.total, (unsigned)littlefs_cfg.used);
    }
}

void ControlModule::initialize_mdns()   {
    esp_err_t err = mdns_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Errore inizializzazione mDNS: %s", esp_err_to_name(err));
        return;
    }
    mdns_hostname_set("Control module");
    mdns_instance_name_set("Shelly discovery");
}

void time_sync_notification_cb(struct timeval *tv)  {
    char buffer[32];
    get_formatted_time(buffer, 32);
    ESP_LOGW(TAG, "%s", buffer);
    ESP_LOGI(TAG, "Ora sincronizzata con successo via NTP!");
}

void ControlModule::initialize_ntp()    {
    ESP_LOGI(TAG, "Configurazione NTP per pannello domotico...");
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

    esp_sntp_set_sync_interval(24 * 3600 * 1000);

    esp_sntp_set_sync_mode(SNTP_SYNC_MODE_SMOOTH);

    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("npool.ntp.org");
    config.num_of_servers = 1;
    //config.servers[1] = "ntp1.inrim.it";
    config.servers[0] = "pool.ntp.org";
    config.sync_cb = time_sync_notification_cb;

    esp_netif_sntp_init(&config);
}

// Funzione di utilità da chiamare nel loop della UI per ottenere l'ora corrente
void get_formatted_time(char *time_str, size_t max_len) {
    time_t now;
    struct tm timeinfo;

    time(&now);
    localtime_r(&now, &timeinfo);
    // Se l'anno è inferiore al 2024, l'ESP32 non ha ancora fatto la prima sincronizzazione
    if (timeinfo.tm_year < (2024 - 1900)) {
        snprintf(time_str, max_len, "--:--");
        return;
    }
    // Formatta come "15:41" (usa "%H:%M:%S" se vuoi anche i secondi)
    strftime(time_str, max_len, "%H:%M", &timeinfo);
}

void ControlModule::find_shelly_devices(char *service, char *proto)   {
    mdns_result_t *results = NULL;
    esp_err_t err = mdns_query_ptr(service, proto, 20000, 64, &results);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Query mDNS fallita: %s", esp_err_to_name(err));
        return;
    }
    if (!results) {
        ESP_LOGW(TAG, "Nessun dispositivo Shelly trovato sulla rete.");
        return;
    }
    mdns_result_t *r = results;
    int count = 0;

    while (r) {
        count++;
        ESP_LOGI(TAG, "--- Dispositivo #%d ---", count);
        if (r->instance_name) {
            ESP_LOGI(TAG, "  Nome Istanza : %s", r->instance_name);
        }
        if (r->hostname) {
            ESP_LOGI(TAG, "  Hostname     : %s.local", r->hostname);
        }
        ESP_LOGI(TAG, "  Porta        : %u", r->port);
        mdns_ip_addr_t *a = r->addr;
        while (a) {
            if (a->addr.type == ESP_IPADDR_TYPE_V4) {
                ESP_LOGI(TAG, "  IPv4         : " IPSTR, IP2STR(&a->addr.u_addr.ip4));
            } else if (a->addr.type == ESP_IPADDR_TYPE_V6) {
                ESP_LOGI(TAG, "  IPv6         : " IPV6STR, IPV62STR(a->addr.u_addr.ip6));
            }
            a = a->next;
        }
        // Estrae i record TXT (es. gen=2, app=Plus1PM, ver=1.x.x)
        if (r->txt_count > 0) {
            ESP_LOGI(TAG, "  Record TXT:");
            for (size_t t = 0; t < r->txt_count; t++) {
                ESP_LOGI(TAG, "    %s = %s",
                         r->txt[t].key,
                         r->txt[t].value ? r->txt[t].value : "");
            }
        }
        r = r->next;
    }
    mdns_query_results_free(results);
}

char *read_json_file(FILE *f)    {
    char *buffer=NULL;
    fseek(f, 0, SEEK_END);
    int32_t size=ftell(f);
    fseek(f, 0, SEEK_SET);
    buffer=(char *)malloc(size+1);
    if (buffer) {
        fread(buffer, 1, size, f);
        buffer[size]=0;
    }
    return buffer;
}

void ControlModule::load_config()   {
    FILE    *f=fopen("/littlefs/user_config.json", "r");
    if (f==NULL)    {
        f=fopen("/littlefs/default_config.json", "r");
    }
    char *json_str=read_json_file(f);
    fclose(f);
    json_config_root=cJSON_Parse(json_str);
    free(json_str);

    load_wifi_config();

    cJSON_Delete(json_config_root);
}

void ControlModule::set_wifi_status(uint32_t status)    {
    xSemaphoreTake(wifitask_cfg.sem, portMAX_DELAY);
    wifitask_cfg.status=status;
    xSemaphoreGive(wifitask_cfg.sem);
}

uint32_t ControlModule::get_wifi_status()   {
    uint32_t retval;
    xSemaphoreTake(wifitask_cfg.sem, portMAX_DELAY);
    retval=wifitask_cfg.status;
    xSemaphoreGive(wifitask_cfg.sem);
    return retval;
}

void ControlModule::set_wifi_status_flags(uint32_t flags)  {
    xSemaphoreTake(wifitask_cfg.sem, portMAX_DELAY);
    wifitask_cfg.status|=flags;
    xSemaphoreGive(wifitask_cfg.sem);
}

void ControlModule::clear_wifi_status_flags(uint32_t flags)    {
    wifitask_cfg.status&=(~flags);
}

void ControlModule::service_wifi_msg(message *msg)  {
    if (msg->wifi_msg.status&WIFI_FLAG_CONNECTED)  {
        status|=CM_CONNECTED;
        if (!(status&CM_SERVICES_STARTED))  {
            initialize_mdns();
            initialize_ntp();
            find_shelly_devices("_shelly", "_tcp");
            find_shelly_devices("_http", "_tcp");
            status|=CM_SERVICES_STARTED;
        }
    }
}

void ControlModule::load_wifi_config()  {
    cJSON *networks = cJSON_GetObjectItem(json_config_root, "networks");
    if (!cJSON_IsArray(networks)) {
        return;
    }
    wifitask_cfg.network_count=0;
    wifitask_cfg.current_network_index=0;
    cJSON *item=NULL;
    cJSON_ArrayForEach(item, networks) {
        if (wifitask_cfg.network_count>=MAX_NETWORKS) break;
        cJSON *ssid=cJSON_GetObjectItem(item, "ssid");
        cJSON *pass=cJSON_GetObjectItem(item, "password");
        if (cJSON_IsString(ssid) && cJSON_IsString(pass)) {
            ESP_LOGI(TAG, "SSID: %s, PASSWORD: %s", ssid->valuestring, pass->valuestring);
            wifitask_cfg.network_list[wifitask_cfg.network_count].ssid=strndup(ssid->valuestring, 31);
            wifitask_cfg.network_list[wifitask_cfg.network_count].password=strndup(pass->valuestring, 63);
            wifitask_cfg.network_count++;
        }
    }
}



ControlModule::~ControlModule() {
}