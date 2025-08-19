# ESP Thread Border Router Board Factory Verification Process

## How to build (Developer only, skip when Factory Verification testing)
```
cd ~/<your-tbr-folder>/esp-thread-br
sh ./tools/generate_factory_test_bin/factory_test_bin_gen.sh v5.4.2
```

## Hardware Requirements
- ESP Thread Border Router Board V1.2
- ESP32-H2 DevKit
- A PC
- A 2.4G Wi-Fi Router

## Firmware Requirements
- [esp-thread-br firmware](firmwares/ot_br_firmware.bin)
- [esp-ot-cli firware](firmwares/ot_cli_firmware.bin)

## Environment Requirements
1. To connect the `UART` port of `ESP32-H2` with the PC, and start it up using the following commands.
```
esptool.py -p /dev/ttyUSB0 erase_flash

esptool.py -p /dev/ttyUSB0 -b 2000000 write_flash 0 firmwares/ot_cli_firmware.bin

```
- Wait for the Thread network formation to complete for about 30 seconds.

2. Power on `Wi-Fi router`.

## Verification Steps

1. To connect the `USB2` port of `ESP Thread Border Router Board` with the PC.
- Burn firmware
```
esptool.py -p /dev/ttyACM0 erase_flash

esptool.py -p /dev/ttyACM0 -b 2000000 write_flash 0 firmwares/ot_br_firmware.bin

```

2. Please place the ESP32-H2 and Wi-Fi router near ESP Thread Border Router Board.

- If the ESP Thread Border Router Board print the following string on the Linux terminal, the verification has passed; otherwise, it has failed.
```
|  Detected Wi-Fi networks  |
```
and 
```
|  Detected Thread networks  |
```
Eg passed log output:
```
I (274) esp_image: segment 4: paddr=0016bc40 vaddr=40377690 sizeI (295) esp_image: segment 5: paddr=0017def8 vaddr=600fe000 size=0001ch (    28) load
I (304) boot: Loaded app from partition at offset 0x20000
I (304) boot: Disabling RNG early entropy source...
I (305) cpu_start: Multicore app
I (314) cpu_start: Pro cpu start user code
I (314) cpu_start: cpu freq: 160000000 Hz
I (314) app_init: Application information:
I (315) app_init: Project name:     esp_ot_br
I (315) app_init: App version:      v1.2-dirty
I (315) app_init: Compile time:     Aug 19 2025 14:39:08
I (315) app_init: ELF file SHA256:  fd427c779...
I (315) app_init: ESP-IDF:          v5.4.2-dirty
I (315) efuse_init: Min chip rev:     v0.0
I (316) efuse_init: Max chip rev:     v0.99 
I (316) efuse_init: Chip rev:         v0.2
I (316) heap_init: Initializing. RAM available for dynamic allocation:
I (316) heap_init: At 3FCAEA78 len 0003AC98 (235 KiB): RAM
I (316) heap_init: At 3FCE9710 len 00005724 (21 KiB): RAM
I (316) heap_init: At 3FCF0000 len 00008000 (32 KiB): DRAM
I (317) heap_init: At 600FE01C len 00001FCC (7 KiB): RTCRAM
I (318) spi_flash: detected chip: gd
I (318) spi_flash: flash io: dio
W (318) spi_flash: Detected size(8192k) larger than the size in the binary image header(4096k). Using the size in the binary image header.
I (319) sleep_gpio: Configure to isolate all GPIO pins in sleep state
I (319) sleep_gpio: Enable automatic switching of GPIO sleep configuration
I (320) main_task: Started on CPU0
I (330) main_task: Calling app_main()
I (380) mdns_mem: mDNS task will be created from internal RAM
I (380) RCP_UPDATE: RCP: using update sequence 0
I (380) uart: ESP_INTR_FLAG_IRAM flag not set while CONFIG_UART_ISR_IN_IRAM is enabled, flag updated
I (380) OPENTHREAD: spinel UART interface initialization completed
I (380) main_task: Returned from app_main()
I(390) OPENTHREAD:[I] P-SpinelDrive-: co-processor reset: RESET_POWER_ON
E(390) OPENTHREAD:[C] P-SpinelDrive-: Software reset co-processor successfully
I(430) OPENTHREAD:[I] CslTxScheduler: Set frame request ahead: 26605 usec
I(430) OPENTHREAD:[I] ChildSupervsn-: Timeout: 0 -> 190
I (440) esp_ot_br: Internal RCP Version: openthread-esp32/99e8fe41e70-b945928d7; esp32h2;  2025-07-29 08:34:41 UTC
I (440) esp_ot_br: Running  RCP Version: openthread-esp32/99e8fe41e70-b945928d7; esp32h2;  2025-07-29 08:34:41 UTC
I (450) OPENTHREAD: OpenThread attached to netif
> I (450) pp: pp rom version: e7ae62f
I (450) net80211: net80211 rom version: e7ae62f
I (460) wifi:wifi driver task: 3fcbd7ec, prio:23, stack:6144, core=0
I (460) wifi:wifi firmware version: bea31f3
I (460) wifi:wifi certification version: v7.0
I (460) wifi:config NVS flash: enabled
I (460) wifi:config nano formatting: enabled
I (460) wifi:Init data frame dynamic rx buffer num: 32
I (460) wifi:Init static rx mgmt buffer num: 5
I (460) wifi:Init management short buffer num: 32
I (460) wifi:Init dynamic tx buffer num: 32
I (470) wifi:Init static tx FG buffer num: 2
I (470) wifi:Init static rx buffer size: 1600
I (470) wifi:Init static rx buffer num: 10
I (470) wifi:Init dynamic rx buffer num: 32
I (470) wifi_init: rx ba win: 6
I (470) wifi_init: accept mbox: 6
I (470) wifi_init: tcpip mbox: 32
I (470) wifi_init: udp mbox: 6
I (470) wifi_init: tcp mbox: 6
I (470) wifi_init: tcp tx win: 5760
I (470) wifi_init: tcp rx win: 5760
I (470) wifi_init: tcp mss: 1440
I (470) wifi_init: WiFi IRAM OP enabled
I (470) wifi_init: WiFi RX IRAM OP enabled
I (480) phy_init: phy_version 701,f4f1da3a,Mar  3 2025,15:50:10
I (530) wifi:mode : sta (cc:8d:a2:29:99:90)
I (540) wifi:enable tsf
> Total 27 Wi-Fi APs scanned
| ID  |        SSID           |  RSSI  |  Channel |
+-----+-----------------------+--------+----------+
|  0  |   OTBR-TEST2          |   -35  |    6     |
|  1  |   ot_testbed_1        |   -36  |    6     |
|  2  |   ot_testbed_3        |   -36  |   13     |
|  3  |   ot_testbed_4        |   -38  |   13     |
|  4  |   otcisrp             |   -41  |   11     |
|  5  |   esp-office-2.4G     |   -43  |    1     |
|  6  |   esp-office-2.4G     |   -43  |   13     |
|  7  |   esp-guest           |   -44  |   13     |
|  8  |   303-mesh            |   -44  |   13     |
|  9  |   ChipTE              |   -45  |    1     |
Done
|  Detected Wi-Fi networks  |

| PAN  | MAC Address      | Ch | dBm | LQI |
| e5e8 | d2a8c24203b06aa0 | 11 | -67 |  10 |
| 2201 | 4e02917bb1954904 | 15 | -46 |  11 |
| aca2 | 2ed70eddb11cb740 | 19 | -59 |  11 |
| aca2 | fa70f99158beeefa | 19 | -56 |  10 |
| a16d | 1ab9b9db7185e479 | 19 | -58 |   9 |
| 8df9 | f2df2b70f3c1fc17 | 25 | -48 |   9 |
| d06d | 2a36953be9c66c8d | 25 | -50 |  11 |
| d06d | f6300911dda25b99 | 25 | -50 |  10 |
| 8df9 | 6a2110401bd4da5a | 25 | -56 |  11 |
| 1234 | c638cd50e512d026 | 26 | -42 |   6 |
| 1234 | b6cffd8b965f6e3c | 26 | -36 |   7 |
| 1234 | 82cd0da2ce53f335 | 26 | -47 |  10 |
| 1234 | 3e1192dd5db26c9a | 26 | -44 |   8 |
| 1234 | 421541d2a14dcbb1 | 26 | -75 |   8 |
| 1234 | b6779600bded647d | 26 | -48 |   9 |
| 1234 | cabe3f81a33a4086 | 26 | -54 |   9 |
| 1234 | a2b37520b9df86f0 | 26 | -56 |  10 |
| 1234 | 4a50270b7e205437 | 26 | -46 |   9 |
| 1234 | fa8f08ac9f3b3a6f | 26 | -50 |   9 |
| 1234 | 56f85f9c8505c851 | 26 | -63 |  11 |
| 1234 | d62711a7cd927577 | 26 | -55 |  11 |
|  Detected Thread networks  |
++------------------------------------------------------------------------++
|       ESP-Thread-BR SDK: https://github.com/espressif/esp-thread-br      |
++------------------------------------------------------------------------++

Done

```