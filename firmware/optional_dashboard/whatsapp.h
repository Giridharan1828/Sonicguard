#pragma once
/*
  SonicGuard WhatsApp alerts (optional add-on, needs internet)
  ------------------------------------------------------------
  Sends a WhatsApp text to YOUR number when the status becomes CRITICAL
  (and, optionally, when it returns to NORMAL) using the free CallMeBot service.
  Only a short text is sent. Audio never leaves the device.

  SETUP (once):
   1. Get your CallMeBot API key: follow CallMeBot's official WhatsApp API page
      (add their contact, send "I allow callmebot to send me messages",
      they reply with your apikey).
   2. Fill in the 4 lines below. KEEP THIS FILE PRIVATE (it holds your key).
   3. Turn on your phone's Wi-Fi hotspot (2.4 GHz). The ESP32 cannot use 5 GHz.

  Add to your sketch (after the dashboard lines):
    #include "whatsapp.h"                 // near the other #includes
    waBegin();                            // in setup(), after dashboardBegin();
    waNotify((int)confirmed, confirmed == ST_CRITICAL ? causeText(lastCritLabel)
                                                      : causeText(lastNormLabel), conf);
                                          // in loop(), after dashboardUpdate(...)
*/
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ======== FILL THESE IN ========
#define WA_WIFI_SSID   "YourHotspotName"
#define WA_WIFI_PASS   "YourHotspotPassword"
#define WA_PHONE       "91XXXXXXXXXX"     // country code + number, no "+", no spaces
#define WA_APIKEY      "XXXXXX"           // from CallMeBot
// ===============================

#define WA_COOLDOWN_MS    60000UL   // at most one CRITICAL message per minute
#define WA_SEND_RECOVERY  1         // 1 = also message when it returns to NORMAL
#define WA_MAX_AGE_MS     60000UL   // drop a message that could not be sent within a minute

static char waMsg[200];
static volatile bool waPending = false;
static volatile uint32_t waQueuedAt = 0;
static uint32_t waLastSent = 0;
static int waPrev = -1;

static String waEncode(const char *s) {
  String o;
  char b[4];
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { snprintf(b, sizeof(b), "%%%02X", c); o += b; }
  }
  return o;
}

static void waTask(void *) {
  for (;;) {
    if (waPending) {
      if (millis() - waQueuedAt > WA_MAX_AGE_MS) {
        waPending = false;
        Serial.println("WhatsApp: no internet within a minute, message dropped");
      } else if (WiFi.status() == WL_CONNECTED) {
        char local[200];
        strlcpy(local, waMsg, sizeof(local));
        waPending = false;
        WiFiClientSecure client;
        client.setInsecure();   // demo: skips certificate checking
        HTTPClient http;
        String url = String("https://api.callmebot.com/whatsapp.php?phone=") + WA_PHONE +
                     "&text=" + waEncode(local) + "&apikey=" + WA_APIKEY;
        if (http.begin(client, url)) {
          int code = http.GET();
          Serial.printf("WhatsApp send -> HTTP %d\n", code);
          http.end();
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

// Call after dashboardBegin(). Joins your hotspot in the background; the dashboard hotspot keeps working.
static void waBegin() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(WA_WIFI_SSID, WA_WIFI_PASS);
  xTaskCreatePinnedToCore(waTask, "wa", 12288, NULL, 1, NULL, 0);
  Serial.println("WhatsApp alerts: joining Wi-Fi in the background");
}

// status: 0 NORMAL, 1 WARNING, 2 CRITICAL. Call once per window; it only sends on a change.
static void waNotify(int status, const char *cause, float conf) {
  if (waPrev == -1) { waPrev = status; return; }
  int prev = waPrev;
  waPrev = status;
  if (status == prev) return;

  const char *head = NULL;
  if (status == 2) head = "ALERT: CRITICAL";
  else if (WA_SEND_RECOVERY && prev == 2 && status == 0) head = "Back to NORMAL";
  if (!head) return;
  if (status == 2 && waLastSent != 0 && millis() - waLastSent < WA_COOLDOWN_MS) return;

  snprintf(waMsg, sizeof(waMsg), "SonicGuard %s - %s (%d%% confidence). Uptime %lus.",
           head, cause, (int)(conf * 100), (unsigned long)(millis() / 1000));
  waQueuedAt = millis();
  waPending = true;
  if (status == 2) waLastSent = millis();
}
