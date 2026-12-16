# M5Stack Unit CamS3

What we need for functionality
- M5Stack Unit CamS3 board with OV2640 or PY260 5MP camera module [ here ](#esp32)
- Supported camera modules [here](#cam_modules)
- How to flash binary files to board from Linux/MAC/Windows [ here ](#flash_fw)
- How to compile software in the Arduino IDE [ here ](#arduino_cfg)
- How to reset the configuration to factory settings [here](#factory_cfg)
- Status LED [ here ](#status_led)
- Schematic main board is [here](#schematic)
- Power supply [here](#power_supply)
- Potential issue [here](#issue)

<a name="esp32"></a>
## M5Stack Unit CamS3

Basic information:
- On the board missing LED for flash
- Micro SD card slot
- Internal WiFi antenna
- Additional HW must be purchased for programming (Grove2USB-C adapter)
- 16MB FLASH and 8MB external PSRAM
- ESP32-S3-WROOM-1-N16R8 processor module
- PDM microphone, not supported by the firmware

This is a small camera in a plastic case with an ESP32-S3 processor. The board is sold in two versions: **Unit CamS3** with an OV2640 camera module and **Unit CamS3-5MP** with a PY260 camera module. Both versions use the same firmware, the camera is detected automatically. The ESP32-S3 processor is programmed via the processor's USB interface on the Grove port, so the Grove2USB-C adapter is needed. Manufacturer documentation is [here](https://docs.m5stack.com/en/unit/Unit_CamS3) and [here](https://docs.m5stack.com/en/unit/Unit-CAMS3%205MP).

<img src="board.webp" width=50% height=50%>

<a name="cam_modules"></a>
## Supported camera modules

These are currently known or tested camera modules:

| Camera chip | FOV    | Resolution | Tested | Works | Description                              |
|-------------|--------|------------|--------|-------|------------------------------------------|
| OV2640      | 66.5°  |    2MP     |   Yes  |  Yes  | Standard camera module, Unit CamS3       |
| PY260       | 88°    |    5MP     |   Yes  |  Yes  | Unit CamS3-5MP                           |

Limitations of the Unit CamS3-5MP (PY260):
- Supported resolutions are **320x240**, **640x480**, **1280x720**, **1600x1200** and **1920x1080**.
- The camera has only 3 JPEG quality levels, the image quality slider has 3 steps.
- Only brightness, contrast, saturation, white balance mode, horizontal mirror and vertical flip are supported. Exposure and gain are automatic.
- The photos are bigger than with the OV2640, the upload and the stream are slower (about 3.4 FPS at 640x480).
- Tested with the old hardware version of the Unit CamS3-5MP.

<a name="flash_fw"></a>
## How to flash binary files to board from Linux/MAC/Windows

For programming we will use the **Grove2USB-C** adapter connected to the Grove port of the camera. Before the firmware upload, it is necessary to switch the board to bootloader mode. Disconnect the power supply, connect **G0** to **GND** on the pin header and connect the adapter to the computer. After the upload, disconnect **G0** from **GND** and reconnect the power supply.

<img src="board_des.webp" width=40% height=40%>

#### Partitions table for flashing FW

For uploading the firmware, it's important to use this configuration of addresses and files:

ZIP file with build binary files: **m5stack-unit-cams3.zip**

- address **0x0** - **ESP32_PrusaConnectCam.ino.bootloader.bin**
- address **0x8000** - **ESP32_PrusaConnectCam.ino.partitions.bin**
- address **0x10000** - **ESP32_PrusaConnectCam.ino.bin**

**It is important to download the correct binary files! Each type of camera has its own ZIP archive with files for uploading the firmware.**

#### Linux/MAC

You must use the console to upload the firmware on the MAC or Linux platform. First, ensure you have installed esptool for Python. You can find it on the manufacturer's website, ESPRESSIF, [here](https://docs.espressif.com/projects/esp-at/en/latest/esp32/Get_Started/Downloading_guide.html#linux-or-macos).

And command for FLASH FW is here, where **/dev/ttyACM0** is your serial interface for communication with the camera board. This is the command for the first flash FW to MCU.

```
./esptool --chip esp32s3 -p /dev/ttyACM0 -b 921600 --before default_reset --after hard_reset  write_flash --erase-all --flash_mode dio --flash_size 8MB --flash_freq 80m 0x0 ESP32_PrusaConnectCam.ino.bootloader.bin 0x8000 ESP32_PrusaConnectCam.ino.partitions.bin 0x10000 ESP32_PrusaConnectCam.ino.bin
```

This command contains the parameter **--erase-all**, which erases the entire flash in the MCU. So, for just updating the firmware, it is necessary to remove the parameter **--erase-all**; otherwise, the MCU configuration will also be deleted. The basic command list can be found [here](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html)

Here is the command for updating the firmware in the MCU without erasing the MCU configuration

```
./esptool --chip esp32s3 -p /dev/ttyACM0 -b 921600 --before default_reset --after hard_reset  write_flash --flash_mode dio --flash_size 8MB --flash_freq 80m 0x0 ESP32_PrusaConnectCam.ino.bootloader.bin 0x8000 ESP32_PrusaConnectCam.ino.partitions.bin 0x10000 ESP32_PrusaConnectCam.ino.bin
```

Launching the esptool application may be different in different operating systems

#### Windows

The driver should be installed automatically by Windows. SW for FW flash (Flash Download Tools) is [here](https://www.espressif.com/en/support/download/other-tools)

In the first step, you need to open the application **flash download tool**, and select MCU version

<img src="../ESP32-S3-EYE-22/chip_select.jpg" width=25% height=25%>

Then, select the communication port. It's necessary to erase the FLASH using the **ERASE** button before the first firmware flash.

<img src="../ESP32-S3-EYE-22/flash.jpg" width=30% height=30%>

<a name="arduino_cfg"></a>
## How to compile software in the Arduino IDE

Board configuration in the Arduino IDE 2.3.2
- Tools -> Board -> ESP32 Arduino -> ESP32S3 Dev Module
- Tools -> USB CDC on BOOT -> Enabled
- Tools -> CPU Frequency -> 240MHz (WiFi)
- Tools -> Core debug level -> None
- Tools -> USB DFU on BOOT -> Disable
- Tools -> Erase all Flash Before Sketch Upload -> Disable **(first flash, new board = enable. otherwise = disable)**
- Tools -> Events Run On -> Core 0
- Tools -> Flash Mode -> QIO 80MHz
- Tools -> Flash Size -> 8MB (64Mb)
- Tools -> Jtag Adapter -> Disable
- Tools -> Arduino Runs On -> Core 0
- Tools -> USB Firmware MSC On Boot -> Disable
- Tools -> Partition scheme -> Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)
- Tools -> PSRAM -> OPI PSRAM
- Tools -> Upload Mode -> UART0 / Hardware CDC
- Tools -> Upload Speed -> 921600
- Tools -> USB Mode -> Hardware CDC and JTAG
- Tools -> Zigbee mode -> Disable

When flashing the firmware to a new, empty Unit CamS3 device for the first time, it is necessary to use the 'Erase' function. 

This can be found under **Tools** -> **Erase all Flash Before Sketch Upload** -> **Enable**. 

After the initial firmware upload to the MCU, it's necessary to disable this option. If you do not disable this option, your camera configuration will continue to be erased from the flash memory after uploading new firmware from the Arduino IDE.

It is necessary to enable support for the correct board version in the file **mcu_cfg.h** after line 16.

The serial console is available on the USB of the Grove port.

<a name="factory_cfg"></a>
## How to reset configuration to factory settings
To reset the settings to factory defaults, follow these instructions:

- Connect PIN **G8** to **ground**. G8 is on the pin header with EN, G0 and GND (pin order G8, EN, G0, GND), it is not labeled on the case. **G0** cannot be used, it switches the board to bootloader mode.
- **Plug in** the power supply.
- Wait for **10 seconds**.
- After 10 seconds, the **STATUS LED will start flashing**.
- **Disconnect** PIN **G8** from **ground** (but don't disconnect the power supply).
- After disconnecting **G8** from **ground**, the **STATUS LED** will **stop flashing**, and the MCU will **automatically reboot**.
- Now the MCU is in the factory settings.

The configuration can be reset also from the serial console with the command `resetcfg;`, see the [main instructions](../../README.md#serial_cfg).

<a name="status_led"></a>
## Status LED

On the board, there is a status LED (**GPIO14**) that provides a visual indicator of the module's current status
through blinking at defined intervals.

Upon module activation, the LED illuminates. After processor initialization, the LED exhibits different blinking intervals based on the current mode of the module

- **Service AP Mode only:** The LED blinks every **400 ms**, indicating the module's availability in service AP mode.
- **Connecting to WiFi AP:** While connecting to a WiFi Access Point, the LED blinks at intervals of **800 ms**.
- **Connected to WiFi Network:** Upon successful connection to a WiFi network, the LED blinks at intervals of **4000 ms**, signaling a stable connection.
- **Problematic State:** If an issue or error occurs, the LED accelerates its blinking to every **100 ms**.

The approximate boot time of the device is 15-20 seconds.

<a name="schematic"></a>
## Schematic for M5Stack Unit CamS3 board

<img src="schematic.png" width=70% height=70%>

Dimensions

<img src="dimensions.jpg" width=50% height=50%>

<a name="power_supply"></a>
## Power Supply

The device requires a 5V power supply. Power is supplied via the Grove port, for example with the Grove2USB-C adapter.

<a name="issue"></a>
## Potential issue with this board

- The board does not have an LED for flash, the camera flash is disabled. The DHT sensor and the PDM microphone are not supported.
- The board has 16MB FLASH, the firmware uses only 8MB.
