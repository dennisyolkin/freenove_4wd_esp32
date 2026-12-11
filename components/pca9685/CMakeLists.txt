idf_component_register(SRCS "pca9685.c"
                       INCLUDE_DIRS "include"
                       # Public: pca9685.h exposes i2c_master types
                       REQUIRES esp_driver_i2c
                       PRIV_REQUIRES esp_rom)
