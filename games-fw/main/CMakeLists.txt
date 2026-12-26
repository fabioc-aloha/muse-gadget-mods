idf_component_register(
    SRCS "main.c" "snowglobe.c" "gamecv.c" "gyre.c" "genius.c" "slots.c" "qmi8658.c" "imu_events.c" "tone.c" "pmu.c" "voice.cpp" "SanoTTSTiny.cpp" "snt_tiny.c" "snt_nano.c" "snt_kernels_ref.c" "snt_port_default.c"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash esp_lcd esp_driver_i2c esp_timer esp_codec_dev
             lvgl__lvgl waveshare__esp32_s3_touch_amoled_1_75c
)
