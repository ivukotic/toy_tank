#include "wifi_ap.h"

#include <string.h>

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

static const char *TAG = "wifi";

/* XIAO ESP32C6 antenna switch */
#define PIN_RF_SWITCH_POWER  GPIO_NUM_3  /* low = on */
#define PIN_ANTENNA_SELECT   GPIO_NUM_14 /* low = built-in, high = U.FL connector */

static void antenna_init(void)
{
    const gpio_config_t cfg = {
        .pin_bit_mask = BIT64(PIN_RF_SWITCH_POWER) | BIT64(PIN_ANTENNA_SELECT),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));
    ESP_ERROR_CHECK(gpio_set_level(PIN_RF_SWITCH_POWER, 0));
    ESP_ERROR_CHECK(gpio_set_level(PIN_ANTENNA_SELECT, 0));
}

void wifi_ap_start(void)
{
    antenna_init();

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    /* Everything comes from menuconfig; do not let old NVS settings win */
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    wifi_config_t cfg = {
        .ap = {
            .ssid = CONFIG_TANK_WIFI_SSID,
            .password = CONFIG_TANK_WIFI_PASSWORD,
            .ssid_len = strlen(CONFIG_TANK_WIFI_SSID),
            .channel = CONFIG_TANK_WIFI_CHANNEL,
            .authmode = strlen(CONFIG_TANK_WIFI_PASSWORD) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN,
            .max_connection = 4,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_max_tx_power(CONFIG_TANK_WIFI_TX_DBM * 4)); /* 0.25 dBm units */

    ESP_LOGI(TAG, "join \"%s\" and open http://192.168.4.1", CONFIG_TANK_WIFI_SSID);
}
