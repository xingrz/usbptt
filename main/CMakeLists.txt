if(CONFIG_USBPTT_BOARD_M5STICKS3 OR CMAKE_BUILD_EARLY_EXPANSION)
    set(board_source boards/m5sticks3.cpp)
else()
    message(FATAL_ERROR "请选择受支持的 USBPTT 板型")
endif()
idf_component_register(SRCS app_main.cpp usb_audio.cpp usb_descriptors.c ${board_source}
    INCLUDE_DIRS .
    REQUIRES usbptt_core m5unified tinyusb esp_hw_support esp_timer esp_driver_gpio WHOLE_ARCHIVE)
idf_component_get_property(tusb_lib espressif__tinyusb COMPONENT_LIB)
target_include_directories(${tusb_lib} PUBLIC "${CMAKE_CURRENT_LIST_DIR}")
