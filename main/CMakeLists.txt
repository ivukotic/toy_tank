idf_component_register(
    SRCS "main.c" "motors.c" "lights.c" "sound.c" "engine_synth.c" "wifi_ap.c" "web.c"
    INCLUDE_DIRS "."
    EMBED_FILES "index.html"
    PRIV_REQUIRES esp_driver_gpio esp_driver_ledc esp_driver_i2s esp_http_server
                  esp_wifi esp_netif esp_event nvs_flash esp_timer)
