# OpenThread Border Router — M5Stack Tab5 Example

## Overview

This example runs the Thread Border Router on the **M5Stack Tab5** and uses its large 720x1280
touchscreen to demonstrate the Credential Sharing feature in the Thread 1.4 release, in addition to
basic Thread BR functionality. It is the Tab5 counterpart of the
[CoreS3 example](../m5stack_thread_border_router/README.md).

The ePSKc can be generated via the touchscreen and is used to establish a DTLS session with a Thread
Commissioner. Thread credentials can then be retrieved or configured through the secure session.

### System architecture (three chips)

The M5Stack Tab5's host SoC is the **ESP32-P4, which has no radio of its own**, so the border router
is built from three chips:

| Chip      | Role                                                                       |
| --------- | -------------------------------------------------------------------------- |
| ESP32-P4  | Host: application, touchscreen UI, web server                              |
| ESP32-C6  | Wi-Fi backbone (on-board), reached over **esp-hosted / esp_wifi_remote**   |
| ESP32-H2  | Thread radio co-processor (RCP, Spinel over UART) — the **Module Gateway H2** |

The Wi-Fi-over-C6 plumbing is pulled in automatically for the `esp32p4` target by
`protocol_examples_common`; no extra manifest entries are required.

## How to Use the Example

### Hardware Required

- [M5Stack Tab5](https://docs.m5stack.com/en/core/Tab5) (ESP32-P4 host with an on-board ESP32-C6)
- [ESP32-H2 Thread/Zigbee Gateway Module](https://docs.m5stack.com/en/module/Module%20Gateway%20H2)
  connected through the Tab5 **M-Bus**

The Module H2 connects over the M-Bus and is powered through it (unlike the CoreS3, the Tab5 has no
AW9523 Port-C power switch, so no extra power step is needed). The host↔RCP wiring resolves to these
ESP32-P4 GPIOs (see `ESP_BR_BOARD_M5STACK_TAB5` in
[`../common/thread_border_router/Kconfig.projbuild`](../common/thread_border_router/Kconfig.projbuild)):

| Signal              | Kconfig                | ESP32-P4 GPIO |
| ------------------- | ---------------------- | ------------- |
| RCP reset           | `PIN_TO_RCP_RESET`     | 48            |
| RCP boot            | `PIN_TO_RCP_BOOT`      | 7             |
| Host UART → RCP RX  | `PIN_TO_RCP_TX`        | 16            |
| Host UART ← RCP TX  | `PIN_TO_RCP_RX`        | 6             |

> The on-board ESP32-C6 must be running ESP-Hosted slave firmware (it ships pre-flashed on the Tab5).

### IDF Version Required

This example requires [IDF v5.5.4](https://github.com/espressif/esp-idf/tree/v5.5.4) (the M5Stack Tab5
BSP needs IDF >= 5.4). It may not be compatible with older or newer versions of IDF.

### Configure the Project

ESP32-P4 is the SoC on the M5Stack Tab5, so set the target to esp32p4:

```sh
idf.py set-target esp32p4
```

The example is pre-configured via `sdkconfig.defaults` and `sdkconfig.defaults.esp32p4` (the latter is
merged automatically for the esp32p4 target). Most options do not need to be changed. You can modify:

1. Initial OpenThread dataset, such as the `networkkey` and `channel`.
2. Lifetime and port of the Ephemeral Key, via `menuconfig -> ESP Thread Border Router M5Stack Tab5 Example`.

### Create the RCP Firmware Image

First build the [ot_rcp](https://github.com/espressif/esp-idf/tree/master/examples/openthread/ot_rcp)
example in IDF. During the build, the built RCP image is automatically packed into the Border Router
firmware (for the ESP32-H2 target).

### Build, Flash, and Run

```sh
idf.py build
idf.py -p PORT erase-flash flash monitor
```

Follow the steps below to set up the Thread Border Router:

1. **First Boot**: the device starts in SoftAP mode and provides a Wi-Fi configuration web service.
2. **Configure Wi-Fi**:
   - Join the SoftAP network (SSID: `ESP-ThreadBR-xxx`) from your phone or PC.
   - Visit `http://192.168.4.1` to configure the Wi-Fi SSID and password.
3. **Connect and Form Network**: once configured, the device connects to Wi-Fi (through the on-board
   ESP32-C6), forms a Thread network, and acts as a Thread Border Router.

Once completed, the device displays the web server URL on its screen (see
[ESP Thread BR WEB GUI](https://docs.espressif.com/projects/esp-thread-br/en/latest/codelab/web-gui.html)).

The `Share Thread Network Credential` button generates an OpenThread ephemeral key and advertises the
`meshcop-e` service on the Wi-Fi network, allowing a Thread Commissioner to establish a secure session
with the Border Router to retrieve or configure the network credential.

For more usage instructions and Thread Border Router features, refer to the
[ESP Thread BR CodeLab](https://docs.espressif.com/projects/esp-thread-br/en/latest/codelab/index.html).
