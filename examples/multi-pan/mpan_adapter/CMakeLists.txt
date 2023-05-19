# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

# (Not part of the boilerplate)
# This example uses an extra component for common functions such as Wi-Fi and Ethernet connection.
set(EXTRA_COMPONENT_DIRS $ENV{IDF_PATH}/examples/common_components/protocol_examples_common
                         $ENV{IDF_PATH}/examples/common_components/iperf
                         $ENV{ESP_OPENTHREAD_PATH}/components/ieee802154_driver/multi_pan
                         $ENV{ESP_OPENTHREAD_PATH}/components/openthread_br
                         $ENV{ESP_ZBOSS_PATH}/components/esp_zb_sdk
                         $ENV{ESP_ZBOSS_PATH}/components/zboss_cli_command
                         $ENV{ESP_ZBOSS_PATH}/components/zboss_port
                         $ENV{ESP_ZBOSS_PATH}/components/zboss_stack
                         )

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp_mpan_adapter)
