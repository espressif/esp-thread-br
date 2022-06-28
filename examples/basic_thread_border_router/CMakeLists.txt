# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

# (Not part of the boilerplate)
# This example uses an extra component for common functions such as Wi-Fi and Ethernet connection.
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components
    ${CMAKE_CURRENT_SOURCE_DIR}/../common
    $ENV{IDF_PATH}/examples/common_components/iperf
    $ENV{IDF_PATH}/examples/openthread/extension_command
    $ENV{IDF_PATH}/examples/common_components/protocol_examples_common
    $ENV{ESP_OPENTHREAD_PATH}/components/
    ${CMAKE_CURRENT_SOURCE_DIR}/../../components/esp_otbr_server
    )


include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp_ot_br)
