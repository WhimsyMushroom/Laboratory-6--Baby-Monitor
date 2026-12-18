cmake_minimum_required(VERSION 3.16.0)

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/src"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(ESP32_Firmware)

# Xtensa GCC 15.2 can crash in the IRA pass for this ESP-IDF source.
if(TARGET __idf_esp_lcd)
    set_property(SOURCE
        "$ENV{IDF_PATH}/components/esp_lcd/rgb/esp_lcd_panel_rgb.c"
        TARGET_DIRECTORY __idf_esp_lcd
        APPEND PROPERTY COMPILE_OPTIONS "-O0")
endif()

# Xtensa GCC 15.2 can crash in the IRA pass on this ESP-DSP source at -Og.
if(TARGET __idf_espressif__esp-dsp)
    set_property(SOURCE
        "${CMAKE_CURRENT_LIST_DIR}/managed_components/espressif__esp-dsp/modules/conv/float/dspi_conv_f32_ansi.c"
        TARGET_DIRECTORY __idf_espressif__esp-dsp
        APPEND PROPERTY COMPILE_OPTIONS "-O0")
endif()

idf_build_set_property(COMPILE_OPTIONS "-fdiagnostics-color=always" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-unused-variable" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-maybe-uninitialized" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=format=" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-unused-but-set-parameter" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=nonnull-compare" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=stringop-truncation" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-DEI_PORTING_ESPRESSIF=1" APPEND)
