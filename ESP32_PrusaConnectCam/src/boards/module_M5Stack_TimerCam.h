/**
   @file module_M5Stack_TimerCam.h

   @brief Definition of the M5Stack TimerCamera module

   @author Tim van der Heide
   Contact: hello@timvanderheide.com

   https://docs.m5stack.com/en/unit/timercam
   https://docs.m5stack.com/en/unit/timercam_f

   Board configuration in the arduino IDE 2.3.2
   Tools -> Board -> ESP32 Arduino -> M5TimerCAM
   Tools -> CPU Frequency -> 240MHz (WiFi/BT)
   Tools -> Core debug level -> None
   Tools -> Flash frequency -> 80MHz
   Tools -> Flash Mode -> DIO
   Tools -> PSRAM -> Enabled
   Tools -> Partition scheme -> Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)

   LED is on GPIO 2. GPIO 33 is BAT_HOLD (battery power hold), it is not used: the camera runs only with USB power.
   The board has no micro SD card slot.

   @bug: no know bug

*/

#pragma once

#include "../../mcu_cfg.h"

#ifdef M5STACK_TIMERCAMERA

/* --------------- CAMERA CFG -------------------*/
#define PWDN_GPIO_NUM               -1      ///< Power down control pin
#define RESET_GPIO_NUM              15      ///< Reset control pin
#define XCLK_GPIO_NUM               27      ///< External clock pin
#define SIOD_GPIO_NUM               25      ///< SCCB: SI/O data pin
#define SIOC_GPIO_NUM               23      ///< SCCB: SI/O control pin
#define Y9_GPIO_NUM                 19      ///< SCCB: Y9 pin
#define Y8_GPIO_NUM                 36      ///< SCCB: Y8 pin
#define Y7_GPIO_NUM                 18      ///< SCCB: Y7 pin
#define Y6_GPIO_NUM                 39      ///< SCCB: Y6 pin
#define Y5_GPIO_NUM                 5       ///< SCCB: Y5 pin
#define Y4_GPIO_NUM                 34      ///< SCCB: Y4 pin
#define Y3_GPIO_NUM                 35      ///< SCCB: Y3 pin
#define Y2_GPIO_NUM                 32      ///< SCCB: Y2 pin
#define VSYNC_GPIO_NUM              22      ///< Vertical sync pin
#define HREF_GPIO_NUM               26      ///< Line sync pin
#define PCLK_GPIO_NUM               21      ///< Pixel clock pin

/* ------------------ MCU CFG  ------------------*/
#define BOARD_NAME                  F("M5Stack TimerCamera") ///< Board name
#define ENABLE_BROWN_OUT_DETECTION  true    ///< Enable brown out detection
#define ENABLE_PSRAM                true    ///< Enable PSRAM

/* --------------- OTA UPDATE CFG  --------------*/
#define OTA_UPDATE_FW_FILE          PSTR("M5STACK_TIMERCAM.bin") ///< OTA update firmware file name
#define FW_STATUS_LED_PIN           2       ///< GPIO pin for status FW update LED
#define FW_STATUS_LED_LEVEL_ON      HIGH    ///< GPIO pin level for status LED ON

/* --------------- FLASH LED CFG  ---------------*/
#define ENABLE_CAMERA_FLASH         false   ///< Enable camera flash function
#define CAMERA_FLASH_DIGITAL_CTRL   false   ///< Enable camera flash digital control
#define CAMERA_FLASH_PWM_CTRL       false   ///< Enable camera flash PWM control
#define CAMERA_FLASH_NEOPIXEL       false   ///< Enable camera flash NeoPixel control
#define FLASH_GPIO_NUM              4       ///< Flash control pin
#define FLASH_NEOPIXEL_LED_PIN      -1      ///< External flash control pin. RGB LED NeoPixel
#define FLASH_OFF_STATUS            0       ///< PWM intensity LED for OFF. 0-2^FLASH_PWM_RESOLUTION = 0-255
#define FLASH_ON_STATUS             205     ///< PWM intensity LED for ON. limitation to 80%. 2^FLASH_PWM_RESOLUTION * 0.8% = 204
#define FLASH_PWM_FREQ              2000    ///< frequency of pwm [240MHz / (100 prescale * pwm cycles)] = frequency
#define FLASH_PWM_CHANNEL           0       ///< channel 0
#define FLASH_PWM_RESOLUTION        8       ///< range 1-20bit. 8bit = 0-255 range

/* --------------- SD CARD CFG  ---------------*/
#define ENABLE_SD_CARD              false   ///< Enable SD card function. The board has no micro SD card slot
#define ENABLE_SD_CARD_HOTPLUG      false   ///< SD card hotplug. ESP32: false, SD card init during runtime breaks the camera
#define SD_PIN_CLK                  -1      ///< GPIO pin for SD card clock
#define SD_PIN_CMD                  -1      ///< GPIO pin for SD card command
#define SD_PIN_DATA0                -1      ///< GPIO pin for SD card data 0

/* ---------- RESET CFG CONFIGURATION  ----------*/
#define CFG_RESET_PIN               4       ///< GPIO 4 (Grove port) is for reset CFG to default. GPIO 37 (PWR button) has no pull-up
#define CFG_RESET_LED_PIN           2       ///< GPIO for indication of reset CFG
#define CFG_RESET_LED_LEVEL_ON      HIGH    ///< GPIO pin level for status LED ON

/* -------------- STATUS LED CFG ----------------*/
#define STATUS_LED_ENABLE           true    ///< enable/disable status LED
#define STATUS_LED_GPIO_NUM         2       ///< GPIO pin for status LED
#define STATUS_LED_OFF_PIN_LEVEL    HIGH    ///< GPIO pin level for status LED ON

/* -------------- DHT SENSOR CFG ----------------*/
#define DHT_SENSOR_ENABLE           false   ///< enable/disable DHT sensor
#define DHT_SENSOR_PIN              13      ///< GPIO pin for DHT sensor

#endif  // M5STACK_TIMERCAMERA
/* EOF */
