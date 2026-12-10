idf_component_register(SRCS "main.c"
                            "wifi.c"
                            "discovery.c"
                       INCLUDE_DIRS "."
                       # ESP-IDF components used by this one (espressif/mdns comes from idf_component.yml)
                       PRIV_REQUIRES esp_wifi esp_netif esp_event nvs_flash)
