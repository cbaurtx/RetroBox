set(COMPONENT_SRCS "retrobox.c" "playlist.c" "audio.c" "http_helpers.c"
                   "web_ui.c" "net_connect.c" "storage.c" "stations.c")
set(COMPONENT_ADD_INCLUDEDIRS "../components/peripherals/i2c_rot_btn/" "include"
                              "../components/peripherals/ir/"
                              "../components/ethernet_init/" "." "include")

set(COMPONENT_REQUIRES "audio_pipeline" "audio_hal" "esp_peripherals" "audio_stream"
                       "esp_eth" "esp_netif" "spiffs" "nvs_flash"
                       "esp_wifi" "esp_http_client" "esp_http_server")
# set(EXTRA_COMPONENT_DIRS $ENV{IDF_PATH}/examples/wifi/getting_started/station/components/wifi_apps)


set(ulp_app_name "ulp_main")
set(ulp_riscv_sources "../components/peripherals/i2c_rot_btn/ulp/riscv_main.c")
set(ulp_exp_dep_srcs "../components/peripherals/i2c_rot_btn/i2c_rot_btn.c")

set(COMPONENT_EMBED_FILES "../resources/favicon.ico" "upload_script.html")

register_component()

# Fill spiffs file system with defaqukt content. Ereases existing content
spiffs_create_partition_image(storage ../resources FLASH_IN_PROJECT)
