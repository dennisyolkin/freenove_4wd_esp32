idf_component_register(SRCS "pcf8574.c"
                       INCLUDE_DIRS "include"
                       # Public: pcf8574.h exposes i2c_master types
                       REQUIRES esp_driver_i2c)
