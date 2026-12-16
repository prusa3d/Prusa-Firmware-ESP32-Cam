/*
   This code is adapted for the ESP32-CAM board Ai Thinker version

   It's neccesary install support for ESP32 board to the arduino IDE. In the board manager we need add next link
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   Then we can install "ESP32 by Espressif Systems" board in the board manager.
   ESP32 lib version: 4.0.0 (ESP-IDF v6.1.1) by Espressif Systems

   This project uses other libraries. It is necessary to install them in the arduino IDE.
   - Library           - License  - Version - Link
   - ESPAsyncWebServer - LGPL 3.0 - 3.12.1  - https://github.com/mathieucarbou/ESPAsyncWebServer moved to https://github.com/ESP32Async/ESPAsyncWebServer
   - AsyncTCP          - LGPL 3.0 - 3.6.1   - https://github.com/mathieucarbou/AsyncTCP moved to https://github.com/ESP32Async/AsyncTCP
   - ArduinoJson       - MIT      - 7.4.3   - https://github.com/bblanchon/ArduinoJson
   - ArduinoUniqueID   - MIT      - 1.3.0   - https://github.com/ricaun/ArduinoUniqueID
   - arduino-esp32     - LGPL 2.1 - 4.0.0   - https://github.com/espressif/arduino-esp32
   - DHTnew            - MIT      - 0.5.5   - https://github.com/RobTillaart/DHTNew
   - WebSockets        - LGPL 2.1 - 2.7.2   - https://github.com/Links2004/arduinoWebSockets (Library Manager: WebSockets by Markus Sattler)

   Library included in the sketch, it is not installed in the arduino IDE:
   - nanopb            - zlib     - 0.4.9.3 - https://github.com/nanopb/nanopb runtime in src/nanopb, unchanged files from the tag nanopb-0.4.9.3

   Arduino IDE configuration for the MCU are stored in the module_XXX.h file.

   When flashing the firmware to a new, empty ESP32-CAM device for the first time, it is necessary to use the 'Erase' function.
   This can be found under 'Tools' -> 'Erase all Flash Before Sketch Upload' -> 'Enable'.
   After the initial firmware upload to the MCU, it is possible to disable this option.
   If you do not disable this option, your camera configuration will continue to be erased from the flash memory
   after uploading new firmware from the Arduino IDE.

   Project: ESP32 PrusaConnect Camera
   Developed for: Prusa Research, prusa3d.com
   Author: Miroslav Pivovarsky
   e-mail: miroslav.pivovarsky@gmail.com
*/

/* includes */
#include "Arduino.h"
#include <esp_task_wdt.h>
#include <esp_app_desc.h>
#include <ESPmDNS.h>
#include "esp32-hal-cpu.h"

#include "src/web/WebServer.h"
#include "src/system/cfg.h"
#include "src/system/var.h"
#include "mcu_cfg.h"
#include "src/system/system.h"
#include "src/microsd/micro_sd.h"
#include "src/logging/log.h"
#include "src/connect/connect.h"
#include "src/wifi/wifi_mngt.h"
#include "src/serial/serial_cfg.h"
#include "src/socketio/socketio_comm.h"

void setup() {
  /* Serial port for debugging purposes */
  Serial.begin(SERIAL_PORT_SPEED);
#if (ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT)
  /* console over USB CDC. When the PC does not read data, Serial.write waits 20x TX timeout and slows down the logger task */
  Serial.setTxTimeoutMs(SERIAL_USB_CDC_TX_TIMEOUT);
#endif
  /* build: date and time of var.cpp and ELF SHA256 (the same as in the panic output). The date and time are old,
     when var.cpp was not compiled again (Arduino IDE), the ELF SHA256 is different for every build */
  strlcat(SwBuild, ", ELF ", sizeof(SwBuild));
  strlcat(SwBuild, esp_app_get_elf_sha256_str(), sizeof(SwBuild));

  Serial.println(F("----------------------------------------------------------------"));
  Serial.println(F("Start MCU!"));
  Serial.println(F("Prusa ESP32-cam https://prusa3d.cz"));
  Serial.print(F("SW Version: "));
  Serial.println(SW_VERSION);
  Serial.print(F("Build: "));
  Serial.println(SW_BUILD);
#if (CONSOLE_VERBOSE_DEBUG == true)
  Serial.setDebugOutput(true);
#endif

  /* Init EEPROM */
  EEPROM.begin(EEPROM_SIZE);

  /* init system led */
  system_led.init();

  /* init micro SD card and logs */
  SystemLog.SetLogLevel((LogLevel_enum)EEPROM.read(EEPROM_ADDR_LOG_LEVEL));
  SystemLog.Init();
  xTaskCreatePinnedToCore(System_TaskLogger, "Logger", 3840, NULL, 2, &Task_Logger, 0); /*function, description, stack size, parameters, priority, task handle, core*/

  /* init System lib */
  System_Init();

  /* read cfg from EEPROM */
  SystemConfig.Init();
  SystemConfig.CheckResetCfg();
  System_LoadCfg();
  Server_LoadCfg();
  SystemCamera.LoadCameraCfgFromEeprom();
  Connect.LoadCfgFromEeprom();
  SystemWifiMngt.LoadCfgFromEeprom();

  /* init WiFi mngt */
  SystemWifiMngt.Init();

  /* init camera interface */
  SystemCamera.Init();
  SystemCamera.CapturePhoto();
  SystemCamera.CaptureReturnFrameBuffer();

  /* init WEB server */
  Server_InitWebServer();

  /* init class for communication with PrusaConnect */
  Connect.Init();

  /* init Socket.IO communication */
  SystemSocketIo.Init();

  /* init external temperature sensor */
  ExternalTemperatureSensor.Init();

  /* init wdg */
  SystemLog.AddEvent(LogLevel_Info, F("Init WDG"));
  esp_task_wdt_config_t twdt_config;
  twdt_config.timeout_ms = WDG_TIMEOUT;
  twdt_config.idle_core_mask = (1 << portNUM_PROCESSORS) - 1, /* Bitmask of all cores */
    twdt_config.trigger_panic = true;

  esp_task_wdt_init(&twdt_config); /* enable panic so ESP32 restarts */
  esp_task_wdt_reconfigure(&twdt_config);
  ESP_ERROR_CHECK(esp_task_wdt_add(NULL)); /* add current thread to WDT watch */
  esp_task_wdt_reset();                    /* reset wdg */

  /* init tasks */
  SystemLog.AddEvent(LogLevel_Info, F("Start tasks"));
  /* SystemNtpOtaUpdate: the OTA download from GitHub (TLS, HTTPUpdate) needs the most stack, with 5600 B only 428 B free */
  xTaskCreatePinnedToCore(System_TaskMain, "SystemNtpOtaUpdate", 6400, NULL, 1, &Task_SystemMain, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  ESP_ERROR_CHECK(esp_task_wdt_add(Task_SystemMain));
  xTaskCreatePinnedToCore(System_TaskCaptureAndSendPhoto, "CaptureAndSendPhoto", 5200, NULL, 2, &Task_CapturePhotoAndSend, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  ESP_ERROR_CHECK(esp_task_wdt_add(Task_CapturePhotoAndSend));
  xTaskCreatePinnedToCore(System_TaskWifiManagement, "WiFiManagement", 3000, NULL, 3, &Task_WiFiManagement, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  ESP_ERROR_CHECK(esp_task_wdt_add(Task_WiFiManagement));
#if (true == ENABLE_SD_CARD)
  xTaskCreatePinnedToCore(System_TaskSdCardCheck, "CheckMicroSdCard", 2800, NULL, 4, &Task_SdCardCheck, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  ESP_ERROR_CHECK(esp_task_wdt_add(Task_SdCardCheck));
#endif
  xTaskCreatePinnedToCore(System_TaskSerialCfg, "CheckSerialConfiguration", 2800, NULL, 5, &Task_SerialCfg, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  ESP_ERROR_CHECK(esp_task_wdt_add(Task_SerialCfg));
  xTaskCreatePinnedToCore(System_TaskSystemTelemetry, "PrintSystemTelemetry", 3000, NULL, 6, &Task_SystemTelemetry, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  ESP_ERROR_CHECK(esp_task_wdt_add(Task_SystemTelemetry));
  /* system LED blinks from the esp_timer task, without own task */
  if (false == system_led.start()) {
    SystemLog.AddEvent(LogLevel_Error, F("System LED timer start failed"));
  }
  xTaskCreatePinnedToCore(System_TaskWiFiWatchdog, "WiFiWatchdog", 2900, NULL, 8, &Task_WiFiWatchdog, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  ESP_ERROR_CHECK(esp_task_wdt_add(Task_WiFiWatchdog));
  /* SocketIo: the TLS handshake runs in this task (the same as the OTA in SystemNtpOtaUpdate). Not in the WDG, the TLS handshake timeout of the library is 120 s */
  xTaskCreatePinnedToCore(System_TaskSocketIo, "SocketIo", 6400, NULL, 2, &Task_SocketIo, 0); /*function, description, stack size, parameters, priority, task handle, core*/
  //xTaskCreatePinnedToCore(System_TaskSdCardRemove, "SdCardRemove", 3000, NULL, 9, &Task_SdCardFileRemove, 0);                   /*function, description, stack size, parameters, priority, task handle, core*/
  //esp_task_wdt_add(Task_SdCardFileRemove);
  /* stack size of the async_tcp task (web server) is set in the build_opt.h: -DCONFIG_ASYNC_TCP_STACK_SIZE */

  SystemLog.AddEvent(LogLevel_Info, F("MCU configuration done"));

#if (false == CERT_DIAGNOSTIC)
  /* loop() is used only for the certificate diagnostic. The loopTask is deleted and its stack (8 KB) is free for other tasks */
  esp_task_wdt_delete(NULL);
  vTaskDelete(NULL);
#endif
}

void loop() {
  /* reset wdg */
  esp_task_wdt_reset();

#if (true == CERT_DIAGNOSTIC)
  /* one-time diagnostic of the Prusa Connect TLS certificate chain after WiFi connection */
  static bool CertDiagnosticDone = false;
  if ((false == CertDiagnosticDone) && (WL_CONNECTED == WiFi.status())) {
    CertDiagnosticDone = true;
    Connect.CertificateDiagnostic();
  }
#endif

  delay(1000);
}

/* EOF */