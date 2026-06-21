/*
 * FTPClientSample - SD card (SdFat) FTP client demo for the ESP8266
 *
 * This fork targets SD-card storage via the ESP8266 core's bundled SdFat
 * (namespace `sdfat`), instead of the LittleFS/SPIFFS filesystems used by the
 * upstream dplasa/FTPClientServer library. It also adds a small synchronous
 * command API on top of the original transfer-only client:
 *     login(), listFiles(), makeDir(), deleteFileOrDir(), rename(), runCommand()
 *
 * Wiring: a microSD module on the HW SPI bus, CS on GPIO15 below (change as needed).
 *
 * Tested with the ESP8266 Arduino core 2.7.4.
 */
#include <ESP8266WiFi.h>
#include "SdFat.h"
#include <FTPClient.h>

const char *WIFI_SSID = "your-ssid";
const char *WIFI_PASS = "your-password";

#define SD_CS_PIN 15

// The ESP8266 core ships SdFat in the `sdfat` namespace.
sdfat::SdFat sd;

FTPClient ftpClient(sd);

// ServerInfo(login, password, server, port = 21)
FTPClient::ServerInfo ftpInfo("ftpuser", "ftppassword", "192.168.1.10", 21);

void setup()
{
  Serial.begin(115200);
  Serial.println();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(250);
    Serial.print('.');
  }
  Serial.printf("\nWiFi connected, IP %s\n", WiFi.localIP().toString().c_str());

  if (!sd.begin(SD_CS_PIN))
  {
    Serial.println("SD card init failed - check wiring/CS pin");
    return;
  }

  ftpClient.begin(ftpInfo);

  // --- Blocking transfers (recommended for SD-card use) ---
  // Upload a local SD file to the server (STOR)
  ftpClient.transfer("/hello.txt", "/hello.txt", FTPClient::FTP_PUT);
  // Download a remote file to the SD card (RETR)
  ftpClient.transfer("/remote.txt", "/local_copy.txt", FTPClient::FTP_GET);

  // --- High-level command API (added in this fork) ---
  Serial.println(ftpClient.makeDir("/newdir"));
  Serial.println(ftpClient.listFiles("/"));
  Serial.println(ftpClient.rename("/old.txt", "/renamed.txt"));
  Serial.println(ftpClient.deleteFileOrDir("/renamed.txt", true /* pathIsFile */));
}

void loop()
{
  // Only required when you use the non-blocking transfer variants
  // (FTP_PUT_NONBLOCKING / FTP_GET_NONBLOCKING).
  ftpClient.handleFTP();
}
