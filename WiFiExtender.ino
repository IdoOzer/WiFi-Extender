#include <Arduino.h>
#include <WiFi.h>
#include "esp_wifi.h"                   // for the per-client MAC+IP list
#include "esp_wifi_ap_get_sta_list.h"
#include "secrets.h"   // STA_SSID / STA_PASS

#define AP_SSID "ESP32-Extender"
#define AP_PASS "extender1234"   // at least 8 characters

// Own subnet for the AP side
IPAddress ap_ip(192, 168, 50, 1);
IPAddress ap_mask(255, 255, 255, 0);
IPAddress ap_leaseStart(192, 168, 50, 2);
IPAddress ap_dns(8, 8, 8, 8);

// format a 6-byte MAC as AA:BB:CC:DD:EE:FF
String macStr(const uint8_t *m) {
  char b[18];
  sprintf(b, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(b);
}

// seconds since boot as HH:MM:SS
String uptimeStr() {
  unsigned long s = millis() / 1000;
  char b[12];
  sprintf(b, "%02lu:%02lu:%02lu", s / 3600, (s % 3600) / 60, s % 60);
  return String(b);
}

void onEvent(arduino_event_id_t event, arduino_event_info_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      Serial.printf("STA connected to \"%s\"\n", STA_SSID);
      
      break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.print("STA got IP: ");
      Serial.println(WiFi.STA.localIP());

      Serial.print("  gateway: ");
      Serial.println(WiFi.STA.gatewayIP());
      Serial.print("  subnet:  ");
      Serial.println(WiFi.STA.subnetMask());
      Serial.print("  DNS:     ");
      Serial.println(WiFi.STA.dnsIP());
      Serial.printf("  signal:  %d dBm (RSSI)\n", WiFi.STA.RSSI());

      if (WiFi.AP.enableNAPT(true)) Serial.println("NAPT enabled");
      else Serial.println("NAPT FAILED to enable");

      break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:
      Serial.println("STA lost IP, NAPT disabled");
      WiFi.AP.enableNAPT(false);

      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.printf("STA disconnected (reason %d), retrying...\n", info.wifi_sta_disconnected.reason);
      WiFi.AP.enableNAPT(false);

      break;
    case ARDUINO_EVENT_WIFI_AP_START:
      Serial.printf("AP started: SSID \"%s\", IP ", AP_SSID);
      Serial.println(WiFi.AP.localIP());

      break;
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
      Serial.print("AP: device joined  MAC ");
      Serial.println(macStr(info.wifi_ap_staconnected.mac));
      break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
      Serial.print("AP: device left    MAC ");
      Serial.println(macStr(info.wifi_ap_stadisconnected.mac));
      break;
    case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:
      Serial.print("AP: gave device IP ");
      Serial.println(IPAddress(info.wifi_ap_staipassigned.ip.addr));

      break;
    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);   // let the USB serial connection come up
  Serial.println("\n=== ESP32-S3 WiFi Extender ===");
  Serial.printf("Reset reason: %d\n", (int)esp_reset_reason()); // 1=power-on, 3=software, 4=crash, 5/6/7=watchdog, 9=brownout

  Network.onEvent(onEvent);
  WiFi.mode(WIFI_AP_STA);

  Serial.print("STA MAC: ");
  Serial.println(WiFi.STA.macAddress());

  Serial.print("AP  MAC: ");
  Serial.println(WiFi.softAPmacAddress());

  // AP side: new network + DHCP server
  bool okBegin  = WiFi.AP.begin();
  bool okConfig = WiFi.AP.config(ap_ip, ap_ip, ap_mask, ap_leaseStart, ap_dns);
  bool okCreate = WiFi.AP.create(AP_SSID, AP_PASS);
  Serial.printf("AP setup: begin=%d config=%d create=%d\n", okBegin, okConfig, okCreate);
  if (!WiFi.AP.waitStatusBits(ESP_NETIF_STARTED_BIT, 2000)) {
    Serial.println("Failed to start AP!");
    return;
  }

  // STA side: join the home network (NAPT turns on when it gets an IP)
  WiFi.setAutoReconnect(true);
  WiFi.begin(STA_SSID, STA_PASS);
  Serial.printf("Connecting to home WiFi \"%s\"...\n", STA_SSID);
}

void loop() {
  // log status every 10s so you can see its alive
  static unsigned long last = 0;
  if (millis() - last > 10000) {
    last = millis();
    Serial.printf("[status] home WiFi: %s | devices on extender: %d\n", WiFi.STA.connected() ? "connected" : "not connected", WiFi.AP.stationCount());
    Serial.print("[ap] broadcasting SSID \"");
    Serial.print(WiFi.AP.SSID());
    Serial.print("\" at ");
    Serial.print(WiFi.AP.localIP());
    Serial.printf(" | channel %d | mode %d\n", WiFi.channel(), (int)WiFi.getMode());
    Serial.printf("[uptime] %s\n", uptimeStr().c_str());

    // list each connected client with its MAC, IP and signal
    wifi_sta_list_t stas;
    wifi_sta_mac_ip_list_t ipList;
    if (esp_wifi_ap_get_sta_list(&stas) == ESP_OK && esp_wifi_ap_get_sta_list_with_ip(&stas, &ipList) == ESP_OK) {
      for (int i = 0; i < ipList.num; i++) {
        Serial.printf("  client %d: MAC %s  IP %-15s  %d dBm\n", i + 1, macStr(ipList.sta[i].mac).c_str(), IPAddress(ipList.sta[i].ip.addr).toString().c_str(), stas.sta[i].rssi);
      }
    }
  }
  delay(50);
}