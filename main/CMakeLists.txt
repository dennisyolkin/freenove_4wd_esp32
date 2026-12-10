idf_component_register(SRCS "main.c"
                            "wifi.c"
                            "discovery.c"
                            "http_server.c"
                            "http_util.c"
                            "api_status.c"
                       INCLUDE_DIRS "."
                       # ESP-IDF components used by this one
                       # (espressif/mdns and espressif/cjson come from idf_component.yml)
                       PRIV_REQUIRES esp_wifi esp_netif esp_event nvs_flash
                                     esp_http_server esp_timer esp_app_format app_update)
