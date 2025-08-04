
# Hal
file(GLOB_RECURSE HAL_SRCS
    hal/*.c
    hal/*.cpp
)
set(HAL_INCS
    hal/
)

# App - Only include launcher and project tracker
file(GLOB_RECURSE APP_SRCS
    apps/launcher/*.cpp
    apps/app_project_tracker/*.cpp
    apps/utilities/gui_base/*.cpp
    apps/utilities/smooth_menu/src/*.cpp
    apps/app.cpp
)
set(APP_INCS
    apps/
)



idf_component_register(SRCS "main.cpp" ${HAL_SRCS} ${APP_SRCS}
                    INCLUDE_DIRS "." ${HAL_INCS} ${APP_INCS}
                    REQUIRES esp_wifi esp_netif esp_event nvs_flash esp_http_client mbedtls esp-tls
                             esp_timer esp_hw_support soc driver esp_common freertos esp_system
                             LovyanGFX fatfs vfs wear_levelling spiffs partition_table
                             esp_adc esp_pm esp_phy wpa_supplicant esp_https_ota)
