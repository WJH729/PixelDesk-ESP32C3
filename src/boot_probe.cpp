// Minimal startup probe. No panel, network, Preferences, or LittleFS initialization.
// Select environment "boot_probe" explicitly; default remains the full application.
#include <Arduino.h>
#include <esp_system.h>

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.setDebugOutput(true);
  Serial.printf("\nBOOT_PROBE_OK reset_reason=%d heap=%lu\n",
                int(esp_reset_reason()), (unsigned long)ESP.getFreeHeap());
  Serial.flush();
}

void loop() {
  delay(1000);
  Serial.printf("BOOT_PROBE_ALIVE uptime_ms=%lu heap=%lu\n",
                (unsigned long)millis(), (unsigned long)ESP.getFreeHeap());
  Serial.flush();
}
