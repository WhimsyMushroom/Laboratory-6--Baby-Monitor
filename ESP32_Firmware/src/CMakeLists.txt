set(COMMON_DIR "${CMAKE_CURRENT_LIST_DIR}/../..")
set(MODEL_DIR "${COMMON_DIR}/ei_model_v8")
set(EDGE_IMPULSE_DIR "${MODEL_DIR}/edge-impulse-sdk")
set(TFLITE_DIR "${MODEL_DIR}/tflite-model")
set(PARAMS_DIR "${MODEL_DIR}/model-parameters")
set(APP_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../include")

foreach(dir IN ITEMS
    "${EDGE_IMPULSE_DIR}"
    "${TFLITE_DIR}"
    "${PARAMS_DIR}"
)
    if(NOT EXISTS "${dir}")
        message(FATAL_ERROR "Folder not found: ${dir}")
    endif()
endforeach()

file(GLOB_RECURSE app_sources
    "${CMAKE_CURRENT_LIST_DIR}/*.c"
    "${CMAKE_CURRENT_LIST_DIR}/*.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/*.cc"
    "${CMAKE_CURRENT_LIST_DIR}/*.S"
)

file(GLOB_RECURSE ei_sources
    "${EDGE_IMPULSE_DIR}/*.c"
    "${EDGE_IMPULSE_DIR}/*.cc"
    "${EDGE_IMPULSE_DIR}/*.cpp"
    "${EDGE_IMPULSE_DIR}/*.s"
    "${EDGE_IMPULSE_DIR}/*.S"
)

# The Edge Impulse export includes porting files for many different targets.
# Compile only Espressif's porting layer for this ESP32 firmware.
file(GLOB_RECURSE ei_espressif_sources
    "${EDGE_IMPULSE_DIR}/porting/espressif/*.c"
    "${EDGE_IMPULSE_DIR}/porting/espressif/*.cc"
    "${EDGE_IMPULSE_DIR}/porting/espressif/*.cpp"
    "${EDGE_IMPULSE_DIR}/porting/espressif/*.s"
    "${EDGE_IMPULSE_DIR}/porting/espressif/*.S"
)
list(FILTER ei_sources EXCLUDE REGEX "/porting/")
list(APPEND ei_sources ${ei_espressif_sources})

foreach(skip IN ITEMS
    "/CMSIS/"
    "/tensorflow/lite/kernels/internal/tensor_utils.cc"
    "/tensorflow/lite/kernels/custom/tree_ensemble_classifier.cc"
    "/ESP-NN/test_app/"
    "/ESP-NN/tests/"
    "/porting/espressif/esp-dsp/.*"
)
    list(FILTER ei_sources EXCLUDE REGEX "${skip}")
endforeach()

list(REMOVE_DUPLICATES ei_sources)

list(LENGTH ei_sources ei_count)
message(STATUS "Edge-Impulse: ${ei_count} source files found")

file(GLOB tflite_sources
    "${TFLITE_DIR}/tflite_learn_1192433_5_compiled.cpp"
)

if(NOT tflite_sources)
    message(FATAL_ERROR "The expected Edge Impulse model source for project 1192433 was not found")
endif()

list(LENGTH tflite_sources tflite_count)
message(STATUS "Trained model: ${tflite_count} source files found")

idf_component_register(
    SRCS
        ${app_sources}
        ${ei_sources}
        ${tflite_sources}

    INCLUDE_DIRS
        "."
        "${APP_INCLUDE_DIR}"
        "${COMMON_DIR}"
        "${MODEL_DIR}"
        "${TFLITE_DIR}"
        "${PARAMS_DIR}"
        "${EDGE_IMPULSE_DIR}"
        "${EDGE_IMPULSE_DIR}/porting/espressif/ESP-NN/include"
        "${EDGE_IMPULSE_DIR}/porting/espressif/ESP-NN/src/common"

    REQUIRES
        hardware_driver
        sr_ringbuf
        espressif__esp-sr
        espressif__esp_codec_dev
        espressif__esp-dsp
        espressif__rmaker_app_network
        espressif__rmaker_system_ctrl
        esp_driver_uart
        esp_timer
        nvs_flash
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    EI_CLASSIFIER_TFLITE_ENABLE_ESP_NN=1
    EI_CLASSIFIER_TFLITE_ENABLE_ESP_NN_S3=1
)

target_compile_options(${COMPONENT_LIB} PRIVATE
    -O3
    -Wno-error=missing-field-initializers
    -Wno-missing-field-initializers
    -Wno-unused-variable
    -Wno-unused-function
    -Wno-maybe-uninitialized
    -Wno-error=format=
    -Wno-unused-but-set-parameter
    -Wno-error=nonnull-compare
    -Wno-error=stringop-truncation
    -Wno-stringop-truncation
    -Wno-error=uninitialized
    -Wno-deprecated-declarations
    -fno-if-conversion
)

# Xtensa GCC 15.2 can crash in its IRA pass on TFLite's gather kernel at -O3.
# Keep the rest of the model optimized and compile this one source at -O2.
set_source_files_properties(
    "${EDGE_IMPULSE_DIR}/tensorflow/lite/micro/kernels/gather.cc"
    PROPERTIES COMPILE_OPTIONS "-O2"
)
