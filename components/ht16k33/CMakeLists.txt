idf_component_register(SRCS "ht16k33.c"
                       INCLUDE_DIRS "include"
                       # Public: ht16k33.h exposes i2c_master types
                       REQUIRES esp_driver_i2c)
