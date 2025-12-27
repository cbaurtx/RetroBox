# Edit following two lines to set component requirements (see docs)
set(COMPONENT_REQUIRES)
set(COMPONENT_PRIV_REQUIRES audio_sal audio_hal esp_dispatcher esp_peripherals display_service)

if(CONFIG_ESP32S3_PCM5102A_BOARD)
message(STATUS "Current board name is " CONFIG_ESP32S3_PCM5102A_BOARD)
list(APPEND COMPONENT_ADD_INCLUDEDIRS ./include ./esp32s3_pcm5102a_board ./pcm5102a)
set(COMPONENT_SRCS
./esp32s3_pcm5102a_board/board.c
./esp32s3_pcm5102a_board/board_pins_config.c
./pcm5102a/pcm5102a.c
)
endif()

if(CONFIG_ESP32S3_PCM5102AMUX_BOARD)
message(STATUS "Current board name is " CONFIG_ESP32S3_PCM5102AMUX_BOARD)
list(APPEND COMPONENT_ADD_INCLUDEDIRS ./include ./esp32s3_pcm5102a_board ./pcm5102a)
set(COMPONENT_SRCS
./esp32s3_pcm5102a_board/board.c
./esp32s3_pcm5102a_board/board_hal.c
./esp32s3_pcm5102a_board/board_pins_config.c
./pcm5102a/pcm5102a.c
)
endif()

if(CONFIG_ESP32S3_TAS5805M_BOARD)
message(STATUS "Current board name is " CONFIG_ESP32S3_TAS5805M_BOARD)
list(APPEND COMPONENT_ADD_INCLUDEDIRS ./include ./esp32s3_tas5805m_board ./tas5805m_0x58)
set(COMPONENT_SRCS
./esp32s3_tas5805m_board/board.c
./esp32s3_tas5805m_board/board_pins_config.c
./tas5805m_0x58/tas5805m.c
)
endif()

register_component()

IF (IDF_VERSION_MAJOR GREATER 3)
idf_component_get_property(audio_board_lib audio_board COMPONENT_LIB)
set_property(TARGET ${audio_board_lib} APPEND PROPERTY INTERFACE_LINK_LIBRARIES ${COMPONENT_LIB})

ELSEIF (IDF_VERSION_MAJOR EQUAL 3)
set_property(TARGET idf_component_audio_board APPEND PROPERTY INTERFACE_INCLUDE_DIRECTORIES  $<TARGET_PROPERTY:${COMPONENT_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)

ENDIF (IDF_VERSION_MAJOR GREATER 3)
