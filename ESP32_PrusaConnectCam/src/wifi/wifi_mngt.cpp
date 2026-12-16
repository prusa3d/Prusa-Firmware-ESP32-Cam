/**
   @file wifi_mngt.cpp

   @brief 

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/

#include "wifi_mngt.h"

WiFiMngt SystemWifiMngt(&SystemConfig, &SystemLog, &SystemCamera);

/**
   @brief Constructor for WiFiMngt class
   @param Configuration* - pointer to Configuration class
   @param Logs* - pointer to Logs class
   @param Camera* - pointer to Camera class
   @return none
*/  
WiFiMngt::WiFiMngt(Configuration *i_conf, Logs *i_log, Camera *i_cam) {
  config = i_conf;
  log = i_log;
  cam = i_cam;

  Service_LocalIp.fromString(String(SERVICE_LOCAL_IP));
  Service_Gateway.fromString(String(SERVICE_LOCAL_GATEWAY));
  Service_Subnet.fromString(String(SERVICE_LOCAL_MASK));
  Service_Dns.fromString(String(SERVICE_LOCAL_DNS));

  NtpFirstSync = false;
  StartStaWdg = false;
  StaConnectFailCount = 0;
  WifiEapEnable = false;
  StaConnectTimer = NULL;
}

/**
   @brief Loaf cfg from EEPROM
   @param none
   @return none
*/
void WiFiMngt::LoadCfgFromEeprom() {
  WifiSsid = config->LoadWifiSsid();
  WifiPassword = config->LoadWifiPassowrd();
  WifiEapEnable = config->LoadWifiEapEnable();
  WifiEapIdentity = config->LoadWifiEapIdentity();
  WifiEapUsername = config->LoadWifiEapUsername();
  WifiEapPassword = config->LoadWifiEapPassword();
  
  mDNS_record = config->LoadMdnsRecord();
  EnableServiceAp = config->LoadEnableServiceAp();

  NetIpMethod = config->LoadNetworkIpMethod();
  NetStaticIp.fromString(config->LoadNetworkIp());
  NetStaticMask.fromString(config->LoadNetworkMask());
  NetStaticGateway.fromString(config->LoadNetworkGateway());
  NetStaticDns.fromString(config->LoadNetworkDns());
}

/**
   @brief function for init wifi module
   @param none
   @return none
*/
void WiFiMngt::Init() {
  /* check WI-FI mode */
  system_led.setTimer(STATUS_LED_WIFI_AP);

  /* Set Wi-Fi networks */
  SetWifiEvents();
  CreateApSsid();

  /* hostname before WiFi.mode(). The core sets the STA hostname only in WiFi.mode(), when the STA is enabled */
  WiFi.setHostname(DEVICE_HOSTNAME);

  /* check enable service AP mode */
  if (true == GetEnableServiceAp()) {
    log->AddEvent(LogLevel_Info, F("Service AP mode enabled"));
    WiFi.mode(WIFI_AP_STA);
    ServiceMode = true;
    WiFi.softAPConfig(Service_LocalIp, Service_Gateway, Service_Subnet);
    WiFi.softAP(SericeApSsid.c_str(), SERVICE_WIFI_PASS, SERVICE_WIFI_CHANNEL);
    WiFiMode = F("AP + Client");
    log->AddEvent(LogLevel_Info, "Service IP Address: http://" + WiFi.softAPIP().toString());
    
  } else {
    log->AddEvent(LogLevel_Warning, F("Service AP mode disabled!"));
    WiFi.mode(WIFI_STA);
    ServiceMode = false;
    WiFiMode = F("Client");
  }

  /* Set STA IP method. Static or DHCP */
  if (NetIpMethod == NetworkIpMethodStatic) {
    log->AddEvent(LogLevel_Info, F("STA IP Method: Static IP"));
    if (!WiFi.config(NetStaticIp, NetStaticGateway, NetStaticMask, NetStaticDns)) {
      log->AddEvent(LogLevel_Error, F("STA Failed to configure static IP"));
    }
  } else {
    log->AddEvent(LogLevel_Info, F("STA IP Method: DHCP"));
  }
  log->AddEvent(LogLevel_Info, "WiFi MAC: " + WiFi.macAddress());

  esp_wifi_set_ps(WIFI_PS_NONE);
  FirstConnected = false;
  //WiFi.setTxPower(WIFI_POWER_18_5dBm);

  if (config->CheckActifeWifiCfgFlag() == true) {
    if (true == CheckAvailableWifiNetwork(WifiSsid)) {
      WiFiStaConnect();
      log->AddEvent(LogLevel_Warning, "Connecting to WiFi: " + WifiSsid);

#if (WIFI_CLIENT_WAIT_CON == true)
      while (WiFi.status() != WL_CONNECTED) {
        delay(1000);
        log->AddEvent(LogLevel_Verbose, ".");
      }
      WifiCfg.FirstConnected = true;

      /* Print ESP32 Local IP Address */
      log->AddEvent(LogLevel_Info, "WiFi network IP Address: http://" + WiFi.localIP().toString());
#endif
    } else {
      /* SSID not found, connect anyway and retry in WiFiReconnect() */
      log->AddEvent(LogLevel_Warning, "Wifi unavailable at boot: " + WifiSsid + ". Will keep retrying in background");
      WiFiStaConnect();
    }
  } else {
    ScanWiFiNetwork();
  }
  TaskAp_previousMillis = millis();

  /* Init MDNS record */
  log->AddEvent(LogLevel_Info, "Starting mDNS record: http://" + mDNS_record + ".local");
  if (!MDNS.begin(mDNS_record)) {
    log->AddEvent(LogLevel_Error, F("Error starting mDNS"));
  } else {
    log->AddEvent(LogLevel_Info, F("Starting mDNS OK"));
  }
  MDNS.addService("http", "tcp", 80);
}

/**
   @brief function for management wifi network
   @param none
   @return none
*/
void WiFiMngt::WifiManagement() {
  /* check disable service AP */
  unsigned long currentMillis = millis();
  if (currentMillis - TaskAp_previousMillis >= STA_AP_MODE_TIMEOUT) {
    TaskAp_previousMillis = currentMillis;
    if ((true == config->CheckActifeWifiCfgFlag()) && (true == ServiceMode) && (WL_CONNECTED == WiFi.status())
        && (false == FirmwareUpdate.Processing) && (false == cam->GetStreamStatus())) {
      if (WiFi.softAPgetStationNum() == 0) {
        log->AddEvent(LogLevel_Info, F("Disable service AP mode"));
        /* STA stays connected after the mode change. WiFiStaConnect() (WiFi.begin) and WiFi.softAPdisconnect(true) here disconnected the STA again */
        WiFi.mode(WIFI_STA);
        esp_wifi_set_ps(WIFI_PS_NONE);
        //WiFi.begin(WifiSsid, WifiPassword);
        WiFiMode = F("Client");

#if (WIFI_CLIENT_WAIT_CON == true)
        while (WiFi.status() != WL_CONNECTED) {
          delay(1000);
          log->AddEvent(LogLevel_Verbose, ".");
        }
        log->AddEvent(LogLevel_Verbose, "Connected to WiFi");
#endif
        ServiceMode = false;
      } else {
        log->AddEvent(LogLevel_Info, "Client [" + String(WiFi.softAPgetStationNum()) + "] still is connected to Wi-Fi AP!");
      }
    }
  }

  /* check first NTP time sync after boot */
  if ((true == config->CheckActifeWifiCfgFlag()) && (false == NtpFirstSync) && (WL_CONNECTED == WiFi.status())) {
    SyncNtpTime();
  }
}

/**
   @brief CB function for reconnect to wifi network
   @param none
   @return none
*/
void WiFiMngt::WiFiReconnect() {
  if ((WiFi.status() != WL_CONNECTED) && (FirstConnected == true)) {
    /* in arduino-esp32 3.3.x disconnect() also aborts the running connection attempt.
       STA connected to the AP waits for IP address (DHCP): without disconnect. When it gets no IP address, the WiFi watchdog restarts MCU */
    if (true == WiFi.STA.connected()) {
      log->AddEvent(LogLevel_Warning, F("WiFi STA connected to AP, waiting for IP address"));
    } else {
      log->AddEvent(LogLevel_Warning, F("Reconnecting to WiFi. STA"));
      WiFi.reconnect();
      log->AddEvent(LogLevel_Warning, F("Reconnecting to WiFi. STA"));
    }
  } else if ((WiFi.status() != WL_CONNECTED) && (FirstConnected == false) && (true == config->CheckActifeWifiCfgFlag()) && (false == WiFi.STA.connected())) {
    /* not connected since boot (network unavailable at boot, or hidden SSID), retry connection to STA.
       Not when STA is associated and waits for IP address: WiFi.begin() would disconnect it */
    log->AddEvent(LogLevel_Warning, "Not connected to WiFi since boot. Retrying connection to: " + WifiSsid);
    WiFiStaConnect();
  } else if (WiFi.status() == WL_CONNECTED) {
    char cstr[150];
    sprintf(cstr, "Wifi connected. SSID: %s, BSSID: %s, RSSI: %d dBm, IP: %s, TX power: %s", WiFi.SSID().c_str(), WiFi.BSSIDstr().c_str(), WiFi.RSSI(), WiFi.localIP().toString().c_str(), TranslateTxPower(WiFi.getTxPower()).c_str());  //print 3 digits
    log->AddEvent(LogLevel_Info, "WiFi status: " + String(cstr));
  }

  if (Connect.GetBackendAvailabilitStatus() == BackendUnavailable) {
    log->AddEvent(LogLevel_Warning, F("Reconnecting to WiFi. STA. Problem with connecting to backend!"));
    /* in arduino-esp32 3.3.x disconnect() also aborts the running connection attempt. Disconnect only when STA is connected (behavior of arduino-esp32 3.1.x) */
    if (true == WiFi.STA.connected()) {
      WiFi.disconnect();
    }
    WiFi.reconnect();
    Connect.SetBackendAvailabilitStatus(WaitForFirstConnection);
  }
}

/**
   @brief WiFi modem sleep between the beacons of the AP, when nobody uses the web page. Full power for the stream, the firmware update,
          the service AP and during connecting. Called every TASK_SYSTEM, WiFiStaConnect() also sets the full power
   @param none
   @return none
*/
void WiFiMngt::UpdatePowerSave() {
#if (true == WIFI_POWER_SAVE)
  if (WL_CONNECTED != WiFi.status()) {
    return;
  }

  /* WebLastRequest is read before millis(), the web server task can change it in the meantime */
  const uint32_t last_request = WebLastRequest;
  const bool web_active = ((uint32_t)millis() - last_request) < WIFI_POWER_SAVE_DELAY;
  const bool full_power = (true == web_active) || (true == cam->GetStreamStatus()) || (true == FirmwareUpdate.Processing) || (WIFI_STA != WiFi.getMode());
  const wifi_ps_type_t mode = (true == full_power) ? WIFI_PS_NONE : WIFI_PS_MIN_MODEM;

  wifi_ps_type_t current = WIFI_PS_NONE;
  if ((ESP_OK == esp_wifi_get_ps(&current)) && (current != mode)) {
    WiFi.setSleep(mode);
    log->AddEvent(LogLevel_Verbose, F("WiFi power save: "), String((WIFI_PS_NONE == mode) ? "off" : "on"));
  }
#endif
}

/**
   @brief Failed connection to STA, called from the disconnect event. The core repeats the connection immediately after 201 NO_AP_FOUND
          (scan of all channels every ~3 s) and 203 ASSOC_FAIL (~38 attempts per second). The radio is shared with the service AP,
          the phone did not find the service AP. After WIFI_STA_FAST_RETRY_COUNT failures the automatic reconnect of the core is disabled,
          the next connection is done by WiFiReconnect() every TASK_WIFI
   @param uint8_t - disconnect reason
   @return none
*/
void WiFiMngt::StaConnectFailed(uint8_t i_reason) {
  if ((WIFI_REASON_NO_AP_FOUND != i_reason) && (WIFI_REASON_ASSOC_FAIL != i_reason)) {
    return;
  }

  if (StaConnectFailCount < UINT8_MAX) {
    StaConnectFailCount++;
  }

  if ((StaConnectFailCount >= WIFI_STA_FAST_RETRY_COUNT) && (true == WiFi.getAutoReconnect())) {
    WiFi.setAutoReconnect(false);
    log->AddEvent(LogLevel_Warning, "WiFi STA connection failed " + String(StaConnectFailCount) + "x. Next attempt every " + String(TASK_WIFI / 1000) + " s");
  }
}

/**
   @brief STA connected, called from the got IP event. Enable the automatic reconnect of the core again
   @param none
   @return none
*/
void WiFiMngt::StaConnectDone() {
  StaConnectFailCount = 0;
  WiFi.setAutoReconnect(true);
}

/**
   @brief Function for sets WiFi CB calls
   @param none
   @return none
*/
void WiFiMngt::SetWifiEvents() {
  WiFi.onEvent(WiFiMngt_WiFiEventScanDone, WiFiEvent_t::ARDUINO_EVENT_WIFI_SCAN_DONE);
  WiFi.onEvent(WiFiMngt_WiFiEventStationStart, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_START);
  WiFi.onEvent(WiFiMngt_WiFiEventStationStop, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_STOP);
  WiFi.onEvent(WiFiMngt_WiFiEventStationConnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_CONNECTED);
  WiFi.onEvent(WiFiMngt_WiFiEventStationDisconnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent(WiFiMngt_WiFiEventGotIP, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.onEvent(WiFiMngt_WiFiEventLostIP, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_LOST_IP);
  WiFi.onEvent(WiFiMngt_WiFiEventApStart, WiFiEvent_t::ARDUINO_EVENT_WIFI_AP_START);
  WiFi.onEvent(WiFiMngt_WiFiEventApStop, WiFiEvent_t::ARDUINO_EVENT_WIFI_AP_STOP);
  WiFi.onEvent(WiFiMngt_WiFiEventApStaConnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_AP_STACONNECTED);
  WiFi.onEvent(WiFiMngt_WiFiEventApStaDisconnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);
  WiFi.onEvent(WiFiMngt_WiFiEventApStaIpAssigned, WiFiEvent_t::ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED);
  WiFi.onEvent(WiFiMngt_WiFiEventApStaProbeReqRecved, WiFiEvent_t::ARDUINO_EVENT_WIFI_AP_PROBEREQRECVED);
  WiFi.onEvent(WiFiMngt_WiFiEvent);
}

/**
   @brief Function for connect to STA
   @param none
   @return none
   @note https://espressif-docs.readthedocs-hosted.com/projects/arduino-esp32/en/latest/api/wifi.html#sta-connection
*/
void WiFiMngt::WiFiStaConnect() {
  if (config->CheckActifeWifiCfgFlag() == true) {
    system_led.setTimer(STATUS_LED_STA_CONNECTING);

    /* STA, which is still connecting (the core repeats the connection after 201 NO_AP_FOUND), does not accept a new config:
       "sta is connecting, cannot set config". A new SSID and password from the web were used only after the MCU restart. Stop the connecting first */
    if (false == WiFi.STA.connected()) {
      WiFi.disconnect();
      delay(100);
    }

    if (true == WifiEapEnable) {
      /* WiFi Enterprise (WPA2/WPA3-Enterprise), PEAP without CA certificate. Empty identity = username */
      String identity = (WifiEapIdentity.length() > 0) ? WifiEapIdentity : WifiEapUsername;
      const uint8_t *bssid = (true == WiFiStaMultipleNetwork) ? WiFiStaNetworkBssid : NULL;
      WiFi.begin(WifiSsid.c_str(), WPA2_AUTH_PEAP, identity.c_str(), WifiEapUsername.c_str(), WifiEapPassword.c_str(), NULL, NULL, NULL, -1, 0, bssid);
      log->AddEvent(LogLevel_Info, F("Connecting to STA SSID, WiFi Enterprise PEAP"));
    } else if (false == WiFiStaMultipleNetwork) {

#if (WIFI_DISABLE_UNENCRYPTED_STA_PASS_CHECK == true)      
      if (WifiPassword == "") {
        WiFi.begin(WifiSsid);
        log->AddEvent(LogLevel_Info, F("Connecting to STA SSID without password"));
      } else {
        WiFi.begin(WifiSsid, WifiPassword);
      }
#else
      WiFi.begin(WifiSsid, WifiPassword);
#endif

      log->AddEvent(LogLevel_Info, F("Connecting to STA SSID"));
    } else if (true == WiFiStaMultipleNetwork) {
      WiFi.begin(WifiSsid, WifiPassword, 0, WiFiStaNetworkBssid);
      log->AddEvent(LogLevel_Info, F("Connecting to STA BSSID"));
    }
    WiFi.setSleep(false);
    /* after WIFI_STA_FAST_RETRY_COUNT failed connections the next one is done by WiFiReconnect() every TASK_WIFI (StaConnectFailed()) */
    WiFi.setAutoReconnect(StaConnectFailCount < WIFI_STA_FAST_RETRY_COUNT);
  }
}

/**
   @brief Function for connect to STA after WEB_APPLY_CFG_DELAY. Used from the web server, the web response is sent before the WiFi disconnects
   @param none
   @return none
*/
void WiFiMngt::WiFiStaConnectDelayed() {
  if (NULL == StaConnectTimer) {
    esp_timer_create_args_t timer_args = {};
    timer_args.callback = &WiFiMngt::StaConnectTimerCallback;
    timer_args.arg = this;
    timer_args.dispatch_method = ESP_TIMER_TASK;
    timer_args.name = "StaConnect";

    if (ESP_OK != esp_timer_create(&timer_args, &StaConnectTimer)) {
      StaConnectTimer = NULL;
      log->AddEvent(LogLevel_Warning, F("Timer for connect to STA failed, connect now"));
      WiFiStaConnect();
      return;
    }
  }

  /* next request from the web restarts the timer */
  esp_timer_stop(StaConnectTimer);
  esp_timer_start_once(StaConnectTimer, (uint64_t)WEB_APPLY_CFG_DELAY * 1000);
}

/**
   @brief Callback of the esp_timer. Connect to STA
   @param void * - pointer to the WiFiMngt object
   @return none
*/
void WiFiMngt::StaConnectTimerCallback(void *i_arg) {
  ((WiFiMngt *)i_arg)->WiFiStaConnect();
}

/**
   @brief Function for set time from NTP server
   @param none
   @return none
*/
void WiFiMngt::SyncNtpTime() {
  if (WL_CONNECTED == WiFi.status()) {
    /* configure NTP server and timezone to UTC */
    configTime(NTP_GTM_OFFSET_SEC, NTP_DAYLIGHT_OFFSET_SEC, NTP_SERVER_1, NTP_SERVER_2);  // UTC
    log->AddEvent(LogLevel_Info, F("Waiting for NTP time sync: "));
    log->SetNtpTimeSynced(false);

    /* wait maximum 10s for time sync */
    unsigned long startMillis = millis();
    struct tm timeinfo;
    while ((millis() - startMillis) < 10000) {
      if (getLocalTime(&timeinfo)) {
        log->SetNtpTimeSynced(true);
        break;
      }
      yield();
      delay(500);
    }

    /* report sync status */
    if (true == log->GetNtpTimeSynced()) {
      log->AddEvent(LogLevel_Info, F("Sync NTP time done. Set UTC timezone"));
      NtpFirstSync = true;
    } else {
      log->AddEvent(LogLevel_Info, F("Sync NTP time fail"));
    }
  }
}

/**
   @brief Function for scan wifi network
   @param none
   @return none
*/
void WiFiMngt::ScanWiFiNetwork() {
  ScanWifiNetwork("");
}

/**
   @brief Function for scan wifi network and check available wifi network
   @param String - searched wifi network
   @return uint8_t - count of found wifi networks with same SSID
*/
uint8_t WiFiMngt::ScanWifiNetwork(String ssid) {
  log->AddEvent(LogLevel_Info, F("Scan WI-FI networks"));
  log->AddEvent(LogLevel_Info, "Check available WI-FI network: " + ssid);
  uint8_t ret = 0;        ///< total wifi network count
  int bestSignal = -100;  ///< wifi network with best signal (when is available multiple networks with same SSID)
  uint8_t bssid[6] = { 0 };

  /* scan WI-FI networks */
  int n = WiFi.scanNetworks();
  log->AddEvent(LogLevel_Verbose, F("Scan done"));
  JsonDocument doc_json;
  JsonArray wifiArray = doc_json.to<JsonArray>();
  WifiScanJson = "";

  /* make json with each found WI-FI networks */
  if (n <= 0) {
    log->AddEvent(LogLevel_Info, "No networks found! [" + String(n) + "]");
    ret = 0;

  } else {
    log->AddEvent(LogLevel_Info, String(n) + " networks found");
    log->AddEvent(LogLevel_Info, F("Nr | SSID                             | RSSI | CH | BSSID             | Encryption"));

    for (int i = 0; i < n; ++i) {
      /* check available wifi network */
      if (WiFi.SSID(i) == ssid) {
        ret++;

        if (WiFi.RSSI(i) > bestSignal) {
          bestSignal = WiFi.RSSI(i);
          uint8_t *tmp = WiFi.BSSID(i);
          memcpy(bssid, tmp, 6);
        }
      }

      /* make json with available wifi networks */
      JsonObject wifi_arr = wifiArray.add<JsonObject>();
      wifi_arr["ssid"] = WiFi.SSID(i);
      wifi_arr["bssid"] = WiFi.BSSIDstr(i);
      wifi_arr["rssi"] = String(WiFi.RSSI(i));
      wifi_arr["rssi_percentage"] = String(Rssi2Percent(WiFi.RSSI(i)));
      wifi_arr["channel"] = String(WiFi.channel(i));
      wifi_arr["encryption"] = TranslateWiFiEncrypion(WiFi.encryptionType(i));

      // Print SSID and RSSI for each network found
      char formattedString[100] = { '\0' };
      sprintf(formattedString, "%2d | %-32.32s | %4ld | %2ld | %-17s | %s", i + 1,
              WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.channel(i), WiFi.BSSIDstr(i).c_str(), TranslateWiFiEncrypion(WiFi.encryptionType(i)).c_str());
      log->AddEvent(LogLevel_Info, formattedString);
    }
  }
  serializeJson(doc_json, WifiScanJson);

  // Delete the scan result to free memory for code below.
  WiFi.scanDelete();
  log->AddEvent(LogLevel_Verbose, WifiScanJson);

  /* print status */
  if (ret >= 1) {
    log->AddEvent(LogLevel_Info, "SSID: " + ssid + " found, " + String(ret) + "x");
    if (1 < ret) {
      memcpy(WiFiStaNetworkBssid, bssid, 6);
      WiFiStaMultipleNetwork = true;
      char mac[18] = { 0 };
      sprintf(mac, "%02X:%02X:%02X:%02X:%02X:%02X", WiFiStaNetworkBssid[0], WiFiStaNetworkBssid[1], WiFiStaNetworkBssid[2], WiFiStaNetworkBssid[3], WiFiStaNetworkBssid[4], WiFiStaNetworkBssid[5]);
      log->AddEvent(LogLevel_Info, "WiFi roaming found! Connecting to " + String(mac) + " -> " + String(bestSignal) + "dBm, " + String(WiFiStaMultipleNetwork));
    }

  } else {
    log->AddEvent(LogLevel_Info, "SSID: " + ssid + " not found");
    ret = 0;
  }

  return ret;
}

/**
   @brief Function for check available wifi network
   @param String - ssid
   @return bool - true if wifi network is available
*/
bool WiFiMngt::CheckAvailableWifiNetwork(String i_data) {
  uint8_t tmp = ScanWifiNetwork(i_data);
  bool ret = false;
  if (tmp >= 1) {
    ret = true;
  }

  return ret;
}

/**
   @brief Function for create AP SSID name
   @param none
   @return none
*/
void WiFiMngt::CreateApSsid() {
  String name = SERVICE_WIFI_SSID;
#if (true == SERVICE_WIFI_SSID_UID)
  name += "_";
  /* copy just last 3 numbers from ID */
  for (size_t i = UniqueIDsize - 3; i < UniqueIDsize; i++) {
    name += String(UniqueID[i]);
    if (i < (UniqueIDsize - 1))
      name += ".";
  }
#endif

  SericeApSsid = name;
  log->AddEvent(LogLevel_Info, "Service AP SSID: " + SericeApSsid);
}

/**
 * @brief WiFi watchdog for check connection to STA
 * 
 */
void WiFiMngt::WiFiWatchdog() {

  /* when is enabled wifi configuration, and is not connected to wifi network, and is available at least one wifi network */
  if ((true == config->CheckActifeWifiCfgFlag()) && (WL_CONNECTED != WiFi.status()) && (true == GetFirstConnection())) {
    log->AddEvent(LogLevel_Warning, "WiFi WDG. STA connection lost. " + String(StartStaWdg));
    unsigned long currentMillis = millis();
    log->AddEvent(LogLevel_Verbose, "Time: " + String(currentMillis - TaskWdg_previousMillis) + "/" + String(WIFI_STA_WDG_TIMEOUT));
    
    if (false == StartStaWdg) {
      /* without WiFi scan: the scan was only for the log message, and it did not fit in the stack of the WiFiWatchdog task (upstream PR #146) */
      log->AddEvent(LogLevel_Warning, F("WiFi STA connection lost. Start watchdog timer!"));
      StartStaWdg = true;
      TaskWdg_previousMillis = currentMillis;
    }

    if ((true == StartStaWdg) && (currentMillis - TaskWdg_previousMillis >= WIFI_STA_WDG_TIMEOUT)) {
      log->AddEvent(LogLevel_Warning, F("WiFi STA connection lost. WDG timer expired. Restart MCU!"));
      /* restart MCU, or disconnect and connect to WiFi again ? From my point of view, and testing, restart MCU is better */
      log->LoggerFlush(LOGS_RESTART_FLUSH_TIMEOUT);
      ESP.restart();
    }

  } else if (true == StartStaWdg) {
    log->AddEvent(LogLevel_Info, F("WiFi WDG. WiFi STA connection OK. Stop watchdog timer!"));
    StartStaWdg = false;
    TaskWdg_previousMillis = millis();

  }
}

/**
   @brief Convert WiFi signal RSSI to percent
   @param int - rssi
   @return int - percent
*/
int WiFiMngt::Rssi2Percent(int rssi) {
  int signalStrength = 0;
  if (0 == rssi) {
    signalStrength = 0;
  } else {
    if (rssi <= -100)
      signalStrength = 0;
    else if (rssi >= -50)
      signalStrength = 100;
    else
      signalStrength = 2 * (rssi + 100);
  }
  return signalStrength;
}

/**
   @brief function for translate from wifi_power_t to string TX power
   @param wifi_power_t - value
   @return String - value
*/
String WiFiMngt::TranslateTxPower(wifi_power_t data) {
  String ret = "";
  switch (data) {
    case WIFI_POWER_MINUS_1dBm:
      ret = F("-1dBm");
      break;
    case WIFI_POWER_2dBm:
      ret = F("2dBm");
      break;
    case WIFI_POWER_5dBm:
      ret = F("5dBm");
      break;
    case WIFI_POWER_7dBm:
      ret = F("7dBm");
      break;
    case WIFI_POWER_8_5dBm:
      ret = F("8.5dBm");
      break;
    case WIFI_POWER_11dBm:
      ret = F("11dBm");
      break;
    case WIFI_POWER_13dBm:
      ret = F("13dBm");
      break;
    case WIFI_POWER_15dBm:
      ret = F("15dBm");
      break;
    case WIFI_POWER_17dBm:
      ret = F("17dBm");
      break;
    case WIFI_POWER_18_5dBm:
      ret = F("18.5dBm");
      break;
    case WIFI_POWER_19dBm:
      ret = F("19dBm");
      break;
    case WIFI_POWER_19_5dBm:
      ret = F("19.5dBm");
      break;
    case WIFI_POWER_20dBm:
      ret = F("20dBm");
      break;
    case WIFI_POWER_20_5dBm:
      ret = F("20.5dBm");
      break;
    case WIFI_POWER_21dBm:
      ret = F("21dBm");
      break;
  }

  return ret;
}

/**
   @brief function for translate from wl_status_t to string
   @param wl_status_t - value
   @return String - value
   @note https://github.com/esp8266/Arduino/blob/0c897c37a6eab3eab34147219617945a32a9b155/libraries/ESP8266WiFi/src/include/wl_definitions.h#L50
*/
String WiFiMngt::TranslateWiFiStatus(wl_status_t i_wifi_status) {
  String ret = "";
  switch (i_wifi_status) {
    case WL_IDLE_STATUS:
      ret = F("Idle");
      break;
    case WL_NO_SSID_AVAIL:
      ret = F("No SSID available");
      break;
    case WL_SCAN_COMPLETED:
      ret = F("Scan completed");
      break;
    case WL_CONNECTED:
      ret = F("Connected");
      break;
    case WL_CONNECT_FAILED:
      ret = F("Connect failed");
      break;
    case WL_CONNECTION_LOST:
      ret = F("Connection lost");
      break;
    case WL_DISCONNECTED:
      ret = F("Disconnected");
      break;
    case WL_NO_SHIELD:
      ret = F("No WiFi shield");
      break;
    default:
      ret = F("Unkcnown status");
      ret += String(i_wifi_status);
  }
  return ret;
}

/**
   @brief function for translate from wifi_auth_mode_t to string
   @param wifi_auth_mode_t - value
   @return String - value
*/
String WiFiMngt::TranslateWiFiEncrypion(wifi_auth_mode_t i_data) {
  String ret = "";
  switch (i_data) {
    case WIFI_AUTH_OPEN:
      ret = F("open");
      break;
    case WIFI_AUTH_WEP:
      ret = F("WEP");
      break;
    case WIFI_AUTH_WPA_PSK:
      ret = F("WPA");
      break;
    case WIFI_AUTH_WPA2_PSK:
      ret = F("WPA2");
      break;
    case WIFI_AUTH_WPA_WPA2_PSK:
      ret = F("WPA+WPA2");
      break;
    case WIFI_AUTH_WPA2_ENTERPRISE:
      ret = F("WPA2-EAP");
      break;
    case WIFI_AUTH_WPA3_PSK:
      ret = F("WPA3");
      break;
    case WIFI_AUTH_WPA2_WPA3_PSK:
      ret = F("WPA2+WPA3");
      break;
    case WIFI_AUTH_WAPI_PSK:
      ret = F("WAPI");
      break;
    case WIFI_AUTH_OWE:
      ret = F("OWE");
      break;
    case WIFI_AUTH_WPA_ENTERPRISE:
      ret = F("WPA-EAP");
      break;
    case WIFI_AUTH_WPA3_ENTERPRISE:
      ret = F("WPA3-EAP");
      break;
    case WIFI_AUTH_WPA2_WPA3_ENTERPRISE:
      ret = F("WPA2+WPA3-EAP");
      break;
    case WIFI_AUTH_WPA3_ENT_192:
      ret = F("WPA3-EAP-192");
      break;
    default:
      ret = F("unknown");
  }

  return ret;
}

/**
   @brief function for get service AP SSID name
   @param none
   @return String - value
*/
String WiFiMngt::GetServiceApSsid() {
  return SericeApSsid;
}

/**
   @brief function for get STA SSID name
   @param none
   @return String - value
*/
String WiFiMngt::GetStaSsid() {
  return WifiSsid;
}

/**
   @brief function for get STA BSSID 
   @param none
   @return String - value
*/
String WiFiMngt::GetStaBssid() {
  return WiFi.BSSIDstr();
}

/**
   @brief function for get STA password
   @param none
   @return String - value
*/
String WiFiMngt::GetStaPassword() {
  return WifiPassword;
}

/**
   @brief function for get STA status
   @param none
   @return String - value
*/
String WiFiMngt::GetStaStatus() {
  return TranslateWiFiStatus(WiFi.status());
}

/**
   @brief function for get STA IP
   @param none
   @return String - value
*/
String WiFiMngt::GetStaIp() {
  return WiFi.localIP().toString();
}

/**
   @brief function for get available wifi networks
   @param none
   @return String - value
*/
String WiFiMngt::GetAvailableWifiNetworks() {
  return WifiScanJson;
}

/**
   @brief function for get Wi-Fi mode
   @param none
   @return String - value
*/  
String WiFiMngt::GetWiFiMode() {
  return WiFiMode;
}

/**
 * @brief function for get Wi-Fi MAC address
 * 
 * @return String - value
 */
String WiFiMngt::GetWifiMac() {
  return String(WiFi.macAddress());
}

/**
   @brief function for get mDNS record
   @param none
   @return String - value
*/
String WiFiMngt::GetMdns() {
  return mDNS_record;
}

/**
 * @brief function for get status about enable service AP mode
 * 
 * @return true 
 * @return false 
 */
bool WiFiMngt::GetEnableServiceAp() {
  return EnableServiceAp;
}

/**
   @brief function for get first time NTP sync status
   @param none
   @return bool - value
*/
bool WiFiMngt::GetNtpFirstTimeSync() {
  return NtpFirstSync;
}

/**
 * @brief get first connection status
 * 
 * @return bool - status 
 */
bool WiFiMngt::GetFirstConnection() {
  return FirstConnected;
}

/**
   @brief function for get STA IP method
   @param none
   @return uint8_t - value. 0 - DHCP, 1 - Static
*/
uint8_t WiFiMngt::GetNetIpMethod() {
  return NetIpMethod;
}

/**
   @brief function for get static IP configuration
   @param none
   @return String - value
*/
String WiFiMngt::GetNetStaticIp() {
  return NetStaticIp.toString();
}

/**
 * @brief function for get static mask configuration
 * 
 * @return String 
 */
String WiFiMngt::GetNetStaticMask() {
  return NetStaticMask.toString();;
}

/**
 * @brief function for get static gateway configuration
 * 
 * @return String 
 */
String WiFiMngt::GetNetStaticGateway() {
  return NetStaticGateway.toString();;
}

/**
 * @brief function for get static DNS configuration
 * 
 * @return String 
 */
String WiFiMngt::GetNetStaticDns() {
  return NetStaticDns.toString();;
}

/**
   @brief function for set STA credentials
   @param String - ssid
   @param String - password
   @return none
*/
void WiFiMngt::SetStaCredentials(String i_ssid, String i_pass) {
  WifiSsid = i_ssid;
  config->SaveWifiSsid(WifiSsid);

  WifiPassword = i_pass;
  config->SaveWifiPassword(WifiPassword);

  config->SaveWifiCfgFlag(CFG_WIFI_SETTINGS_SAVED);
}

/**
   @brief function for set STA SSID
   @param String - STA SSID name
   @return none
*/
void WiFiMngt::SetStaSsid(String i_ssid) {
  WifiSsid = i_ssid;
  config->SaveWifiSsid(WifiSsid);
}

/**
   @brief function for set STA password
   @param String - STA password
   @return none
*/
void WiFiMngt::SetStaPassword(String i_pass) {
  WifiPassword = i_pass;
  config->SaveWifiPassword(WifiPassword);
}

/**
 * @brief Set enable service AP mode after MCU boot
 * 
 * @param i_data 
 */
void WiFiMngt::SetEnableServiceAp(bool i_data) {
  EnableServiceAp = i_data;
  config->SaveEnableServiceAp(EnableServiceAp);
}

/**
   @brief function for connect to STA
   @param none
   @return none
*/
void WiFiMngt::ConnectToSta() {
  config->SaveWifiCfgFlag(CFG_WIFI_SETTINGS_SAVED);
  WiFiStaConnect();
}

/**
   @brief function for get active wifi configuration flag
   @param none
   @return bool - value
*/
bool WiFiMngt::GetkActifeWifiCfgFlag() {
  return config->CheckActifeWifiCfgFlag();
}

/**
   @brief function for set mDNS record
   @param String - mDNS record
   @return none
*/
void WiFiMngt::SetMdns(String i_data) {
  mDNS_record = i_data;
  config->SaveMdnsRecord(mDNS_record);
}

/**
   @brief function for change of the host name in the running mDNS responder, without restart
   @param none
   @return bool - true = changed, false = the new name is used after restart
*/
bool WiFiMngt::ApplyMdns() {
  esp_err_t ret = mdns_hostname_set(mDNS_record.c_str());
  if (ESP_OK != ret) {
    log->AddEvent(LogLevel_Warning, "mDNS record not changed, it is used after restart. Error: " + String(ret));
    return false;
  }

  log->AddEvent(LogLevel_Info, "mDNS record changed: http://" + mDNS_record + ".local");
  return true;
}

/**
   @brief function for set first connection flag
   @param bool - data
   @return none
*/
void WiFiMngt::SetFirstConnection(bool i_data) {
  FirstConnected = i_data;
}

/**
   @brief function for set static IP configuration
   @param bool - data
   @return none
*/
void WiFiMngt::SetNetworkConfig(String i_ip, String i_mask, String i_gw, String i_dns) {
  NetStaticIp.fromString(i_ip);
  NetStaticMask.fromString(i_mask);
  NetStaticGateway.fromString(i_gw);
  NetStaticDns.fromString(i_dns);

  config->SaveNetworkIp(NetStaticIp.toString());
  config->SaveNetworkMask(NetStaticMask.toString());
  config->SaveNetworkGateway(NetStaticGateway.toString());
  config->SaveNetworkDns(NetStaticDns.toString());
}

/**
   @brief function for set STA IP method. 0 - DHCP, 1 - Static
   @param uint8_t - data
   @return none
*/
void WiFiMngt::SetNetIpMethod(uint8_t i_data) {
  NetIpMethod = i_data;
  config->SaveNetworkIpMethod(NetIpMethod);
}

/**
   @brief function for get WiFi Enterprise (PEAP) enable status
   @param none
   @return bool - status
*/
bool WiFiMngt::GetStaEapEnable() {
  return WifiEapEnable;
}

/**
   @brief function for get WiFi Enterprise anonymous identity
   @param none
   @return String - identity
*/
String WiFiMngt::GetStaEapIdentity() {
  return WifiEapIdentity;
}

/**
   @brief function for get WiFi Enterprise username
   @param none
   @return String - username
*/
String WiFiMngt::GetStaEapUsername() {
  return WifiEapUsername;
}

/**
   @brief function for set WiFi Enterprise credentials. Connect only when WiFi Enterprise is enabled
   @param String - anonymous identity, empty = username
   @param String - username
   @param String - password
   @return none
*/
void WiFiMngt::SetStaEapCredentials(String i_identity, String i_user, String i_pass) {
  WifiEapIdentity = i_identity;
  config->SaveWifiEapIdentity(WifiEapIdentity);

  WifiEapUsername = i_user;
  config->SaveWifiEapUsername(WifiEapUsername);

  WifiEapPassword = i_pass;
  config->SaveWifiEapPassword(WifiEapPassword);

  if (true == WifiEapEnable) {
    WiFiStaConnectDelayed();
  }
}

/**
   @brief function for enable/disable WiFi Enterprise (PEAP) and connect to STA again
   @param bool - true = enable
   @return bool - false = enable refused, SSID, username or password is not saved
*/
bool WiFiMngt::SetStaEapEnable(bool i_data) {
  if ((true == i_data) && ((WifiSsid.length() == 0) || (WifiEapUsername.length() == 0) || (WifiEapPassword.length() == 0))) {
    log->AddEvent(LogLevel_Warning, F("WiFi Enterprise: SSID, username or password is not saved"));
    return false;
  }

  if (i_data == WifiEapEnable) {
    return true;
  }

  WifiEapEnable = i_data;
  config->SaveWifiEapEnable(WifiEapEnable);

  if (true == WifiEapEnable) {
    config->SaveWifiCfgFlag(CFG_WIFI_SETTINGS_SAVED);
  } else {
    /* back to the WiFi password. The WiFi driver uses EAP until it is disabled */
    esp_wifi_sta_enterprise_disable();
  }
  WiFiStaConnectDelayed();

  return true;
}

/* ----------------------- Static function ----------------------- */

/**
   @brief CB function event about scan wifi networks done
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventScanDone(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi networks scan done"));
}

/**
   @brief CB function for event start station
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventStationStart(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi STA start"));
}

/**
   @brief CB function for event stop station
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventStationStop(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi STA stop"));
}

/**
   @brief CB function for event got information about check station connected
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventStationConnected(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi connected to STA"));
}

/**
   @brief CB function for got IP after connecting to wifi network
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventGotIP(WiFiEvent_t event, WiFiEventInfo_t info) {
  system_led.setTimer(STATUS_LED_STA_CONNECTED);
  SystemLog.AddEvent(LogLevel_Info, "WiFi Got IP address: " + WiFi.localIP().toString());
  SystemLog.AddEvent(LogLevel_Info, "WiFi Got mask: " + WiFi.subnetMask().toString());
  SystemLog.AddEvent(LogLevel_Info, "WiFi Got gateway: " + WiFi.gatewayIP().toString());
  SystemLog.AddEvent(LogLevel_Info, "WiFi Got DNS 1: " + WiFi.dnsIP(0).toString());
  SystemLog.AddEvent(LogLevel_Info, "WiFi Got DNS 2: " + WiFi.dnsIP(1).toString());
  SystemWifiMngt.SetFirstConnection(true);
  SystemWifiMngt.StaConnectDone();

  /* update device information */
  Connect.UpdateDeviceInformation();

  /* first NTP time sync after boot is done in the WiFiMngt::WifiManagement() (WiFi management task).
     In arduino-esp32 3.3.x the network event callbacks run with locked network event mutex,
     and SyncNtpTime() blocks the callback up to 10s. */
}

/**
   @brief CB function for lost IP after connecting to wifi network
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventLostIP(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi lost IP address"));
}

/**
   @brief CB function for got information about disconnecting from wifi network

   REASON_UNSPECIFIED              = 1,
   REASON_AUTH_EXPIRE              = 2,
   REASON_AUTH_LEAVE               = 3,
   REASON_ASSOC_EXPIRE             = 4,
   REASON_ASSOC_TOOMANY            = 5,
   REASON_NOT_AUTHED               = 6,
   REASON_NOT_ASSOCED              = 7,
   REASON_ASSOC_LEAVE              = 8,
   REASON_ASSOC_NOT_AUTHED         = 9,
   REASON_DISASSOC_PWRCAP_BAD      = 10,
   REASON_DISASSOC_SUPCHAN_BAD     = 11,
   REASON_IE_INVALID               = 13,
   REASON_MIC_FAILURE              = 14,
   REASON_4WAY_HANDSHAKE_TIMEOUT   = 15,
   REASON_GROUP_KEY_UPDATE_TIMEOUT = 16,
   REASON_IE_IN_4WAY_DIFFERS       = 17, 
   REASON_GROUP_CIPHER_INVALID     = 18,
   REASON_PAIRWISE_CIPHER_INVALID  = 19,
   REASON_AKMP_INVALID             = 20,
   REASON_UNSUPP_RSN_IE_VERSION    = 21,
   REASON_INVALID_RSN_IE_CAP       = 22,
   REASON_802_1X_AUTH_FAILED       = 23,
   REASON_CIPHER_SUITE_REJECTED    = 24,
   REASON_BEACON_TIMEOUT           = 200,
   REASON_NO_AP_FOUND              = 201,
   REASON_AUTH_FAIL                = 202,
   REASON_ASSOC_FAIL               = 203,
   REASON_HANDSHAKE_TIMEOUT        = 204,

   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
   @note https://github.com/espressif/arduino-esp32/blob/04963009eedfbc1e0ea2e1378ae69e7cebda6fd6/tools/sdk/include/esp32/esp_event_legacy.h
*/
void WiFiMngt_WiFiEventStationDisconnected(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Warning, String("WiFi disconnected from access point. Reason: ") + String(info.wifi_sta_disconnected.reason));
  system_led.setTimer(STATUS_LED_ERROR);
  SystemWifiMngt.StaConnectFailed(info.wifi_sta_disconnected.reason);
}

/**
   @brief CB function for start AP
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventApStart(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi AP start"));
}

/**
   @brief CB function for stop AP
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventApStop(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi AP stop"));
}

/**
   @brief CB function for AP STA connected
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventApStaConnected(WiFiEvent_t event, WiFiEventInfo_t info) {
  uint8_t mac[6] = { 0 };
  char msg[100] = { '\0' };
  memcpy(mac, info.wifi_ap_staconnected.mac, 6);
  sprintf(msg, "WiFi AP STA. station connected to AP, MAC: %02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  SystemLog.AddEvent(LogLevel_Info, msg);
}

/**
   @brief CB function for AP STA disconnected
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventApStaDisconnected(WiFiEvent_t event, WiFiEventInfo_t info) {
  uint8_t mac[6] = { 0 };
  char msg[100] = { '\0' };
  memcpy(mac, info.wifi_ap_stadisconnected.mac, 6);
  // String(info.wifi_ap_stadisconnected.reason)
  sprintf(msg, "WiFi AP STA. station dicconnected from AP, MAC: %02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  SystemLog.AddEvent(LogLevel_Info, msg);
}

/**
   @brief CB function for AP STA IP assigned
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventApStaIpAssigned(WiFiEvent_t event, WiFiEventInfo_t info) {
  IPAddress stationIP = info.wifi_ap_staipassigned.ip.addr;
  SystemLog.AddEvent(LogLevel_Info, "WiFi AP STA. IP assigned to connected station. IP: " + stationIP.toString());
}

/**
   @brief CB function for AP STA probe request received
   @param WiFiEvent_t
   @param WiFiEventInfo_t
   @return none
*/
void WiFiMngt_WiFiEventApStaProbeReqRecved(WiFiEvent_t event, WiFiEventInfo_t info) {
  SystemLog.AddEvent(LogLevel_Info, F("WiFi AP STA receive probe request packet in soft-AP interface"));
}

/**
 * @brief CB function for print all WiFi events
 * 
 * https://github.com/espressif/arduino-esp32/blob/9eb7dc6f7bddf98600f6e8de3ccc19cc8ba5281b/libraries/WiFi/examples/WiFiClientEvents/WiFiClientEvents.ino
 * 
 * @param event 
 */
void WiFiMngt_WiFiEvent(WiFiEvent_t event) {
  SystemLog.AddEvent(LogLevel_Info, "[WiFi-event]: " + String(event) + ". ", false, true);

  switch (event) {
    case ARDUINO_EVENT_WIFI_READY:                SystemLog.AddEvent(LogLevel_Info, F("WiFi interface ready"), true, false); break;
    case ARDUINO_EVENT_WIFI_SCAN_DONE:            SystemLog.AddEvent(LogLevel_Info, F("Completed scan for access points"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_START:            SystemLog.AddEvent(LogLevel_Info, F("WiFi client started"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_STOP:             SystemLog.AddEvent(LogLevel_Info, F("WiFi clients stopped"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:        SystemLog.AddEvent(LogLevel_Info, F("Connected to access point"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:     SystemLog.AddEvent(LogLevel_Info, F("Disconnected from WiFi access point"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_AUTHMODE_CHANGE:  SystemLog.AddEvent(LogLevel_Info, F("Authentication mode of access point has changed"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:           SystemLog.AddEvent(LogLevel_Info, F("Obtained IP address"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:          SystemLog.AddEvent(LogLevel_Info, F("Lost IP address and IP address is reset to 0"), true, false); break;
    case ARDUINO_EVENT_WIFI_AP_START:             SystemLog.AddEvent(LogLevel_Info, F("WiFi access point started"), true, false); break;
    case ARDUINO_EVENT_WIFI_AP_STOP:              SystemLog.AddEvent(LogLevel_Info, F("WiFi access point  stopped"), true, false); break;
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:      SystemLog.AddEvent(LogLevel_Info, F("Client connected"), true, false); break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:   SystemLog.AddEvent(LogLevel_Info, F("Client disconnected"), true, false); break;
    case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:     SystemLog.AddEvent(LogLevel_Info, F("Assigned IP address to client"), true, false); break;
    case ARDUINO_EVENT_WIFI_AP_PROBEREQRECVED:    SystemLog.AddEvent(LogLevel_Info, F("Received probe request"), true, false); break;
    case ARDUINO_EVENT_WIFI_AP_GOT_IP6:           SystemLog.AddEvent(LogLevel_Info, F("AP IPv6 is preferred"), true, false); break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP6:          SystemLog.AddEvent(LogLevel_Info, F("STA IPv6 is preferred"), true, false); break;
    default:                                      SystemLog.AddEvent(LogLevel_Info, F("Unknown event"), true, false); break;
  }
}

/* EOF */