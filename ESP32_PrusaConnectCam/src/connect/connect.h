/**
   @file connnect.h

   @brief library for communication with prusa connect backend

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   @bug: no know bug
*/
#pragma once

#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <esp_task_wdt.h>
#include <Arduino.h>
#include <ArduinoJson.h>

#include "../wifi/wifi_mngt.h"
#include "../../mcu_cfg.h"
#include "../system/var.h"
#include "../logging/log.h"
#include "../camera/camera.h"
#include "../system/cfg.h"
#include "../certificate/Certificate.h"
#include "../web/WebServer.h"
#include "connect_types.h"

class WiFiMngt;
class Configuration;
class Camera;

class PrusaConnect {
private:
  uint16_t RefreshInterval;                       ///< interval for sending photo to backend [s]
  String BackendReceivedStatus;                   ///< status of backend response
  BackendAvailabilitStatus BackendAvailability;   ///< status of backend availability
  bool SendDeviceInformationToBackend;            ///< flag for sending device information to backend
  uint16_t SendingIntervalCounter;                ///< counter for sending interval, represents seconds
  bool SnapshotUploadEnable;                      ///< sending photo to backend enabled. Disabled from the server (Socket.IO), only in RAM, after the start enabled
  bool SnapshotUploadRequest;                     ///< photo requested from the web page or from the server, it is sent also with the disabled sending
  bool EnableTimelapsPhotoSave;                   ///< flag for saving photo to SD card
  String TimelapsLastFileName;                    ///< last timelaps photo name without the index and suffix
  uint16_t TimelapsFileIndex;                     ///< last index of the timelaps photo with the same name

  String Token;                                   ///< token for backend communication
  String Fingerprint;                             ///< fingerprint for backend communication 
  String PrusaConnectHostname;                    ///< hostname of prusa connect backend          

  Configuration *config;                          ///< pointer to configuration object
  Logs *log;                                      ///< pointer to logs object
  Camera *camera;                                 ///< pointer to camera object
  WiFiMngt *wifi;                                 ///< pointer to wifi object

  bool SendDataToBackend(String *, int, String, String, String, SendDataToBackendType);

public:
  PrusaConnect(Configuration*, Logs*, Camera*, WiFiMngt*);
  ~PrusaConnect(){};

  void Init();
  void LoadCfgFromEeprom();

  void TakePicture();
  void SendPhotoToBackend();
  void SendInfoToBackend();
  void TakePictureAndSendToBackend();
  String ProcessHttpResponseCode(int);
  bool ProcessHttpResponseCodeBool(int);
  void UpdateDeviceInformation();

  void SetRefreshInterval(uint16_t);
  void SetToken(String);
  void SetBackendAvailabilitStatus(BackendAvailabilitStatus);
  void SetPrusaConnectHostname(String);
  void SetTimeLapsPhotoSaveStatus(bool);
  void SetSnapshotUploadEnable(bool);

  void SavePhotoToSdCard();
#if (true == CERT_DIAGNOSTIC)
  void CertificateDiagnostic();
#endif

  uint16_t GetRefreshInterval();
  String GetBackendReceivedStatus();
  String GetToken();
  String GetFingerprint();
  String GetPrusaConnectHostname();
  BackendAvailabilitStatus GetBackendAvailabilitStatus();
  String CovertBackendAvailabilitStatusToString(BackendAvailabilitStatus);
  bool GetTimeLapsPhotoSaveStatus();
  bool GetSnapshotUploadEnable();

  void IncreaseSendingIntervalCounter();
  void SetSendingIntervalCounter(uint16_t);
  void SetSendingIntervalExpired();
  uint16_t GetSendingIntervalCounter();
  bool CheckSendingIntervalExpired();
};

extern PrusaConnect Connect;  ///< PrusaConnect object

/* EOF */