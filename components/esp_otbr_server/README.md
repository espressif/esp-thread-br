| Supported Targets | ESP32 | ESP32-S2 | ESP32-S3 | ESP32-C3 |
| ----------------- | ----- | -------- | -------- | -------- |

# OpenThread Border Router Server Example

## Overview

This example demonstrates an [OpenThread border router](https://openthread.io/guides/border-router).

## How to use example

### Hardware Required

The following SoCs are required to run this example:
* An ESP32 series Wi-Fi SoC (ESP32, ESP32-C, ESP32-S, etc) loaded with this ot_br example.
* An ESP32-H2 802.15.4 SoC loaded with [ot_rcp](../ot_rcp) example.
* Another ESP32-H2 SoC loaded with [ot_cli](../ot_cli) example. Enable `OPENTHREAD_JOINER` option in menuconfig before compiling the example.

Connect the two SoCs via UART, below is an example setup with ESP32 DevKitC and ESP32-H2 DevKitC:
![thread_br](../../doc/images/thread-border-router-esp32-esp32h2.jpg)

ESP32 pin | ESP32-H2 pin
----------|-------------
   GND    |      G
   GPIO4  |      TX
   GPIO5  |      RX

### Configure the project

```
idf.py menuconfig
```
Two ways are provided to setup the Thread Border Router in this example:

- Auto Start:
Enable `OPENTHREAD_BR_AUTO_START`, configure the `CONFIG_EXAMPLE_WIFI_SSID` and `CONFIG_EXAMPLE_WIFI_PASSWORD` with your access point's ssid and psk.
The device will connect to Wi-Fi and form a Thread network automatically after bootup.

- Manual mode:
Disable `OPENTHREAD_BR_AUTO_START` and enable `OPENTHREAD_CLI_ESP_EXTENSION`. `wifi` command will be added for connecting the device to the Wi-Fi network.

- Set flash size:
Jump to `Serial flasher config`, choose the `Flash size` which size is greater than 4MB

- Start Server:
Enable `OPENTHREAD_BR_START_SERVER`, web server function would be started up.


### Build, Flash, and Run

Build the project and flash it to the board, then run monitor tool to view serial output:

```
idf.py -p PORT build flash monitor
```
The server address will be show in terminal.
```bash
I (8821) example_connect: Got IPv4 event: Interface "example_connect: sta" address: 192.168.203.238
I (8831) example_connect: Connected to example_connect: sta
I (8831) example_connect: - IPv4 address: 192.168.203.238
I (8841) example_connect: - IPv6 address: fe80:0000:0000:0000:3694:54ff:feb8:35c0, type: ESP_IPI (8861) http_Server: task priority size: 5
I (8861) http_Server: =======================server start========================

I (8871) http_Server: http://192.168.203.238:80/index.html

I (8871) http_Server: ===========================================================
```

If the `OPENTHREAD_BR_AUTO_START` option is enabled, The device will be connected to the configured Wi-Fi and Thread network automatically then act as the border router.

```bash
I(8921) OPENTHREAD:[N] Platform------: RCP API Version: 5
I(9131) OPENTHREAD:[I] Settings------: Read NetworkInfo {rloc:0x4400, extaddr:7aa1d1693527868e, role:leader, mode:0x0f, version:3, keyseq:0x0, ...
I(9131) OPENTHREAD:[I] Settings------: ... pid:0x14f8a604, mlecntr:0x37d79, maccntr:0x37aa0, mliid:072c703bd2d5f53b}
I(9181) OPENTHREAD: OpenThread attached to netif
I(9211) OPENTHREAD:[N] BorderRouter--: BR ULA prefix: fd3e:a1:664a::/48 (loaded)
I(9231) OPENTHREAD:[N] BorderRouter--: Local on-link prefix: fdeb:7b08:1196:0::/64 (loaded)
I(9281) esp_ot_br: Already has network, skip configuring OpenThread network.
```

you can click the `url` to open the server web in your browser.
```
I (11044) http_Server: -------------------------------------------
I (11044) http_Server: /index.html
I (11054) http_Server: -------------------------------------------
I (11064) spiffs: Reading /spiffs/index.html
I (11354) http_Server: -------------------------------------------
I (11354) http_Server: /static/tw-gui.css
I (11354) http_Server: -------------------------------------------
I (11364) spiffs: Reading /spiffs/static/tw-gui.css
I (11604) http_Server: -------------------------------------------
I (11604) http_Server: /static/tw-restful.js
I (11604) http_Server: -------------------------------------------
I (11624) spiffs: Reading /spiffs/static/tw-restful.js
I (11804) http_Server: -------------------------------------------
I (11814) http_Server: /favicon.ico

```
## Web Server

### Main Page
- Here, you can see a brief introduction for Espressif, AIoT and openthread in this page.
![thread_br](../../docs/images/thread-border-router-main-page.png)

### Discover
- Here, you can scan some available thread networks which will be show in the table by clicking 'scan' button.
![thread_br](../../docs/images/thread-border-router-discover.png)

### Form
- You can form a thread network in this section, on the hand, you should fill network's parameters in following table. on the other hand, you should click 'upload message' button to submit message. if these parameters provided by you are correct, the server will execute command and callback.
![thread_br](../../docs/images/thread-border-router-form.png)

### Status
- You can click the navigation bar of thread network status, openthread status will be obtained from openthread border router.
![thread_br](../../docs/images/thread-border-router-status.png)

### Setting
- Setting function would be add in future.
![thread_br](../../docs/images/thread-border-router-setting.png)

### Commission
- Commission function would be add in future.
![thread_br](../../docs/images/thread-border-router-commission.png)

### Topology
- Topology function would be add in future.
![thread_br](../../docs/images/thread-border-router-topology.png)

### Contact
- Contact function would be add in future.
![thread_br](../../docs/images/thread-border-router-contact.png)
