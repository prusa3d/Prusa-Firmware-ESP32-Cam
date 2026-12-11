# M5Stack Timer Camera

What we need for functionality
- M5Stack Timer Camera board with OV3660 camera module [ here ](#esp32)
- Supported camera modules [here](#cam_modules)
- How to flash binary files to board from Linux/MAC/Windows [ here ](#flash_fw)
- How to compile software in the Arduino IDE [ here ](#arduino_cfg)
- How to reset the configuration to factory settings [here](#factory_cfg)
- Status LED [ here ](#status_led)
- Schematic main board is [here](#schematic)
- Power supply [here](#power_supply)
- Potential issue [here](#issue)

<a name="esp32"></a>
## M5Stack Timer Camera

Basic information:
- On the board missing LED for flash
- Without micro SD card slot
- Internal WiFi antenna
- no additional HW is needed for programming
- 4MB FLASH and 8MB external PSRAM
- ESP32-D0WDQ6-V3 processor
- RTC BM8563 and battery connector, not supported by the firmware

This is a small camera in a plastic case with an ESP32 processor and an OV3660 camera module. The board uses a USB-C connector for the power supply, programming and serial console. No additional hardware is required for programming. Manufacturer documentation is [here](https://docs.m5stack.com/en/unit/timercam) and [here](https://docs.m5stack.com/en/unit/timercam_f) (Timer Camera F).

<img src="timercam_01.webp" width=50% height=50%>

<img src="timercam_02.webp" width=30% height=30%> <img src="timercam_05.webp" width=30% height=30%>

Tested with the firmware version 1.1.3: photo, stream, upload to Prusa Connect, change of the resolution and firmware update from file.

<a name="cam_modules"></a>
## Supported camera modules

The board is officially sold with an OV3660 camera module with 66.5° field of view.

These are currently known or tested camera modules:

| Camera chip | FOV    | Resolution | Tested | Works | Description                              |
|-------------|--------|------------|--------|-------|------------------------------------------|
| OV3660      | 66.5°  |    3MP     |   Yes  |  Yes  | Standard camera module                   |

<a name="flash_fw"></a>
## How to flash binary files to board from Linux/MAC/Windows

For programming we will use the USB-C connector

<img src="timercam_06.webp" width=25% height=25%>

#### Partitions table for flashing FW

The partitions table is the same as for the [Ai-Thinker ESP32-cam](../AI_Thinker-ESP32-cam/README.md#flash_fw).

For uploading the firmware, it's important to use this configuration of addresses and files:

ZIP file with build binary files: **m5stack-timercam.zip**

- address **0x1000** - **ESP32_PrusaConnectCam.ino.bootloader.bin**
- address **0x8000** - **ESP32_PrusaConnectCam.ino.partitions.bin**
- address **0x10000** - **ESP32_PrusaConnectCam.ino.bin**

**It is important to download the correct binary files! Each type of camera has its own ZIP archive with files for uploading the firmware.**

#### Linux/MAC

You must use the console to upload the firmware on the MAC or Linux platform. First, ensure you have installed esptool for Python. You can find it on the manufacturer's website, ESPRESSIF, [here](https://docs.espressif.com/projects/esp-at/en/latest/esp32/Get_Started/Downloading_guide.html#linux-or-macos).

And command for FLASH FW is here, where **/dev/ttyUSB0** is your serial interface for communication with the camera board. This is the command for the first flash FW to MCU.

```
./esptool -p /dev/ttyUSB0 -b 460800 --before default_reset --after hard_reset --chip esp32 write_flash --erase-all --flash_mode dio --flash_size 4MB --flash_freq 80m 0x1000 ESP32_PrusaConnectCam.ino.bootloader.bin 0x8000 ESP32_PrusaConnectCam.ino.partitions.bin 0x10000 ESP32_PrusaConnectCam.ino.bin
```

This command contains the parameter **--erase-all**, which erases the entire flash in the MCU. So, for just updating the firmware, it is necessary to remove the parameter **--erase-all**; otherwise, the MCU configuration will also be deleted. The basic command list can be found [here](https://docs.espressif.com/projects/esptool/en/latest/esp32/esptool/basic-commands.html)

Here is the command for updating the firmware in the MCU without erasing the MCU configuration

```
./esptool -p /dev/ttyUSB0 -b 460800 --before default_reset --after hard_reset --chip esp32 write_flash --flash_mode dio --flash_size 4MB --flash_freq 80m 0x1000 ESP32_PrusaConnectCam.ino.bootloader.bin 0x8000 ESP32_PrusaConnectCam.ino.partitions.bin 0x10000 ESP32_PrusaConnectCam.ino.bin
```

Launching the esptool application may be different in different operating systems

#### Windows

On some systems, a driver for the USB to UART converter of the board is necessary, see the [manufacturer documentation](https://docs.m5stack.com/en/unit/timercam). SW for FW flash (Flash Download Tools) is [here](https://www.espressif.com/en/support/download/other-tools)

<img src="../AI_Thinker-ESP32-cam/how%20to%20flash%20chip%20select.jpg" width=25% height=25%>

It's necessary to erase the FLASH using the **ERASE** button before the first firmware flash.

<img src="../AI_Thinker-ESP32-cam/how%20to%20flash.jpg" width=30% height=30%>

<a name="arduino_cfg"></a>
## How to compile software in the Arduino IDE

Board configuration in the Arduino IDE 2.3.2
- Tools -> Board -> ESP32 Arduino -> M5TimerCAM
- Tools -> CPU Frequency -> 240MHz (WiFi/BT)
- Tools -> Core debug level -> None
- Tools -> Erase all Flash Before Sketch Upload -> Disable **(first flash, new board = enable. otherwise = disable)**
- Tools -> Flash frequency -> 80MHz
- Tools -> Flash Mode -> DIO
- Tools -> PSRAM -> Enabled
- Tools -> Partition scheme -> Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)

When flashing the firmware to a new, empty Timer Camera device for the first time, it is necessary to use the 'Erase' function. 

This can be found under **Tools** -> **Erase all Flash Before Sketch Upload** -> **Enable**. 

After the initial firmware upload to the MCU, it's necessary to disable this option. If you do not disable this option, your camera configuration will continue to be erased from the flash memory after uploading new firmware from the Arduino IDE.

It is necessary to enable support for the correct board version in the file **mcu_cfg.h** after line 16.

<a name="factory_cfg"></a>
## How to reset configuration to factory settings
To reset the settings to factory defaults, follow these instructions:

- Connect PIN **GPIO4** on the HY2.0-4P port to **ground**. The PWR button cannot be used.
- **Plug in** the power supply.
- Wait for **10 seconds**.
- After 10 seconds, the **STATUS LED will start flashing**.
- **Disconnect** PIN **GPIO4** from **ground** (but don't disconnect the power supply).
- After disconnecting **GPIO4** from **ground**, the **STATUS LED** will **stop flashing**, and the MCU will **automatically reboot**.
- Now the MCU is in the factory settings.

The configuration can be reset also from the serial console with the command `resetcfg;`, see the [main instructions](../../README.md#serial_cfg).

<a name="status_led"></a>
## Status LED

On the board, there is a status LED (**GPIO2**) that provides a visual indicator of the module's current status
through blinking at defined intervals.

Upon module activation, the LED illuminates. After processor initialization, the LED exhibits different blinking intervals based on the current mode of the module

- **Service AP Mode only:** The LED blinks every **400 ms**, indicating the module's availability in service AP mode.
- **Connecting to WiFi AP:** While connecting to a WiFi Access Point, the LED blinks at intervals of **800 ms**.
- **Connected to WiFi Network:** Upon successful connection to a WiFi network, the LED blinks at intervals of **4000 ms**, signaling a stable connection.
- **Problematic State:** If an issue or error occurs, the LED accelerates its blinking to every **100 ms**.

The approximate boot time of the device is 15-20 seconds.

<a name="schematic"></a>
## Schematic for M5Stack Timer Camera board

The scheme is available [here](Sch_M5TimerCAM.pdf) in PDF format

Datasheets: [ESP32](esp32_datasheet_en.pdf), [OV3660](OV3660_datasheet.pdf)

<a name="power_supply"></a>
## Power Supply

The device requires a 5V power supply. Power is supplied via the USB-C connector. Battery operation is not supported, the camera runs only with an external power supply.

<a name="issue"></a>
## Potential issue with this board

- The board does not have a micro SD card slot. Logs are available only on the serial console, and timelapse photos are not saved.
- The board does not have an LED for flash, the camera flash is disabled. The DHT sensor and the RTC are not supported.
