/* PixelDesk — ESP32-C3 SuperMini + 5 V WS2812B matrix.
 * Arduino ESP32 core 3.3.11, ArduinoJson 7, Adafruit GFX + NeoPixel.
 * PlatformIO entry point. Open the project root containing platformio.ini.
 * The web UI is embedded before each build; no filesystem uploader needed.
 */
#include <Arduino.h>
#include <Network.h>  // Explicit Arduino 3.x dependency for PlatformIO's LDF.
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Adafruit_NeoPixel.h>
#include <time.h>
#include <sys/time.h>
#include <memory>
#include <esp_system.h>
#include "Logic.h"
#include "LogicChecks.h"
#include "WebUI.h"
#include "SafeArtStorage.h"
#include "WeatherSprites.h"
#include "WeatherText.h"
#include "AirQuality.h"
#include "EnvironmentSprites.h"
#include "AirResponse.h"
#include "ClockFace.h"
#include "Rotation.h"
#include "ForecastLogic.h"
#include "ForecastText.h"
#include "MikuTheme.h"

// Both providers can rotate their certificate chains. Use the version-matched
// full framework trust bundle, with hostname and certificate verification.
extern const uint8_t HTTPS_ROOT_BUNDLE_START[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t HTTPS_ROOT_BUNDLE_END[] asm("_binary_x509_crt_bundle_end");

constexpr int DATA_PIN = 5;
constexpr int BRIGHTNESS_PIN = 3;  // ESP32-C3 ADC1_CH3; C3 has no GPIO34.
constexpr uint32_t TRANSITION_MS = 400;
constexpr int MAX_PIXELS = 1024;
constexpr int MAX_ART_WIDTH = 1024;
constexpr int MAX_ART_BYTES = 32768;
constexpr uint32_t WEATHER_INTERVAL = 30UL * 60 * 1000;
constexpr uint32_t WEATHER_CARD_MS = Rotation::ENVIRONMENT_MS;

struct Config {
  String ssid, wifiPass, city = "Shanghai", zone = "Asia/Shanghai";
  String qweatherHost, qweatherKey;
  double lat = 31.2304, lon = 121.4737;
  int utcOffset = 480;  // Fixed offset in minutes; China has no DST.
  int width = 32, height = 8, brightness = 20, maxMA = 1000;
  bool knobEnabled = false;
  bool columns = true, serpentine = true, flipX = false, flipY = false;
  bool grb = true, schedule = true, clock = true, date = true, weather = true, art = true;
  bool humidity = true, airQuality = true;
  int on = 420, off = 1380, pageSeconds = 10, scrollMs = 70;
  String mode = "auto", text = "HELLO!", color = "#58d6ff";
  String clockColor = "#ffffff";
  String theme = "miku";
  uint8_t rotation[Rotation::Count] = {Rotation::Clock, Rotation::Date, Rotation::Temp,
    Rotation::Forecast, Rotation::Low, Rotation::High, Rotation::Humidity,
    Rotation::Aqi, Rotation::AirLevel, Rotation::Pm25, Rotation::Art};
  uint8_t rotationCount = 11;
};

Config cfg;
Preferences prefs;
WebServer server(80);
// The ESP32 NeoPixel constructor creates a FreeRTOS mutex. Defer it until setup,
// after the serial diagnostic marker, rather than doing that in global startup.
Adafruit_NeoPixel& pixelStrip() {
  static Adafruit_NeoPixel instance(256, DATA_PIN, NEO_GRB + NEO_KHZ800);
  return instance;
}
std::unique_ptr<GFXcanvas16> canvas;
ClockFace::Renderer clockFace;
String devicePass, apName;
bool fsOK = false, panelOK = false, weatherBusy = false;
uint32_t lastFrame = 0, pageStart = 0, lastWeatherAttempt = 0, lastReconnect = 0;
uint32_t restartAt = 0, wifiChangeAt = 0, testUntil = 0;
int page = 0, manualPower = -1;  // -1 schedule, 0 off, 1 on; resets at next schedule edge.
int previousSchedule = -1, effectiveBrightness = 0;
uint16_t previousPixels[MAX_PIXELS], outgoingPixels[MAX_PIXELS];
bool previousPixelsValid = false, sliding = false, knobReady = false;
String displayedMode;
uint32_t slideStart = 0, lastKnobSample = 0;
int slideLeft = 0;
int frameDataLeft = 0, previousDataLeft = 0;
bool refreshRequested = true;
bool manualRefreshRequested = false;
uint32_t lastNtpAttempt = 0;
int knobFilterQ8 = 0, knobRaw = 0, knobLevel = 20;
uint8_t artPixels[MAX_ART_BYTES];
uint16_t artWidth = 0, artHeight = 0;
File uploadFile;
bool uploadOK = false, uploadAuthorized = false;
size_t uploadBytes = 0;
uint16_t uploadWidth = 0, uploadHeight = 0;
String uploadError;

struct AirQualityData {
  bool ok, aqiValid, pm25Valid, pm10Valid;
  int aqi; double pm25, pm10;
  time_t fetched; char error[96], attributions[512];
};
struct WeatherRequest {
  double lat, lon; uint32_t generation; bool fetchAir;
  char zone[64], airHost[128], airKey[129];
};
struct ForecastDay {
  bool valid;
  int date, code;
  double low, high;
};
struct WeatherResult {
  bool ok, humidityValid; double temp, humidity; int code;
  ForecastDay forecast[ForecastLogic::DAYS];
  uint32_t generation; time_t fetched; char error[96];
  bool airRequested; AirQualityData air;
};
WeatherResult weatherData = {};
AirQualityData airData = {};
uint32_t weatherGeneration = 1;
QueueHandle_t weatherRequests, weatherResults;

SafeArtStorage& artStorage() {
  static SafeArtStorage instance;
  return instance;
}

const char* resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "software reset";
    case ESP_RST_PANIC: return "panic / exception";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout / low voltage";
    default: return "other";
  }
}
void bootStep(const char* stage) {
  Serial.printf("[BOOT] %s | heap=%lu\n", stage, (unsigned long)ESP.getFreeHeap());
  Serial.flush();
  delay(10);
}

String hhmm(int m) { char b[6]; snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60); return b; }
bool clockReady() {
  time_t now = time(nullptr);
  return now >= 1704067200LL && now <= 4102444800LL;
}
bool localClock(tm& t) {
  time_t now = time(nullptr);
  if (!clockReady()) return false;
  localtime_r(&now, &t);
  return true;
}
void configureTime() {
  // POSIX TZ has reversed sign. Offset is fixed; weather uses IANA timezone independently.
  String tz = "UTC" + String(cfg.utcOffset <= 0 ? "+" : "-") +
              String(abs(cfg.utcOffset) / 60) + ":" + String(abs(cfg.utcOffset) % 60);
  configTzTime(tz.c_str(), "ntp.aliyun.com", "time.cloudflare.com", "pool.ntp.org");
  lastNtpAttempt = millis();
}
void jsonResponse(int code, JsonDocument& doc) {
  String out; serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json; charset=utf-8", out);
}
void reply(int code, const String& message) {
  JsonDocument d; d["ok"] = code < 400; d["message"] = message; jsonResponse(code, d);
}
bool authenticated(bool write = false) {
  if (!server.authenticate("admin", devicePass.c_str())) {
    server.requestAuthentication(BASIC_AUTH, "PixelDesk"); return false;
  }
  // A non-simple header prevents cross-origin browser form POSTs; no CORS is enabled.
  if (write && server.header("X-PixelDesk") != "1") { reply(403, "Missing X-PixelDesk header"); return false; }
  return true;
}
void configJson(JsonDocument& d, bool secrets = false) {
  d["ssid"] = cfg.ssid; if (secrets) d["wifiPass"] = cfg.wifiPass;
  d["city"] = cfg.city; d["lat"] = cfg.lat; d["lon"] = cfg.lon;
  d["qweatherHost"] = cfg.qweatherHost;
  if (secrets) d["qweatherKey"] = cfg.qweatherKey;
  d["zone"] = cfg.zone; d["utcOffset"] = cfg.utcOffset;
  d["width"] = cfg.width; d["height"] = cfg.height;
  d["brightness"] = cfg.brightness; d["maxMA"] = cfg.maxMA;
  d["knobEnabled"] = cfg.knobEnabled;
  d["columns"] = cfg.columns; d["serpentine"] = cfg.serpentine;
  d["flipX"] = cfg.flipX; d["flipY"] = cfg.flipY; d["grb"] = cfg.grb;
  d["schedule"] = cfg.schedule; d["on"] = hhmm(cfg.on); d["off"] = hhmm(cfg.off);
  d["clock"] = cfg.clock; d["date"] = cfg.date; d["weather"] = cfg.weather; d["art"] = cfg.art;
  d["humidity"] = cfg.humidity; d["airQuality"] = cfg.airQuality;
  d["pageSeconds"] = cfg.pageSeconds; d["scrollMs"] = cfg.scrollMs;
  d["mode"] = cfg.mode; d["text"] = cfg.text; d["color"] = cfg.color;
  d["clockColor"] = cfg.clockColor;
  d["theme"] = cfg.theme;
  auto rotation = d["rotation"].to<JsonArray>();
  for (int i = 0; i < cfg.rotationCount; ++i) rotation.add(Rotation::KEYS[cfg.rotation[i]]);
}
void rotationFlags(Config& c) {
  c.clock = c.date = c.weather = c.art = c.humidity = c.airQuality = false;
  for (int i = 0; i < c.rotationCount; ++i) {
    int item = c.rotation[i];
    c.clock |= item == Rotation::Clock || item == Rotation::ClockFull; c.date |= item == Rotation::Date;
    c.art |= item == Rotation::Art; c.weather |= Rotation::environment(item);
    c.humidity |= item == Rotation::Humidity; c.airQuality |= Rotation::air(item);
  }
}
void legacyRotation(Config& c) {
  c.rotationCount = 0;
  if (c.clock) c.rotation[c.rotationCount++] = Rotation::Clock;
  if (c.date) c.rotation[c.rotationCount++] = Rotation::Date;
  if (c.weather || c.mode == "weather") {
    for (int item = Rotation::Temp; item <= Rotation::High; ++item) c.rotation[c.rotationCount++] = item;
    if (c.humidity) c.rotation[c.rotationCount++] = Rotation::Humidity;
    if (c.airQuality) for (int item = Rotation::Aqi; item <= Rotation::Pm25; ++item) c.rotation[c.rotationCount++] = item;
  }
  if (c.art) c.rotation[c.rotationCount++] = Rotation::Art;
  if (!c.rotationCount) c.rotation[c.rotationCount++] = Rotation::Clock;
  rotationFlags(c);
}
bool mergeConfig(JsonDocument& d, Config& c, String& error) {
  // Accept only known keys, and require their exact JSON types.
  for (JsonPair item : d.as<JsonObject>()) {
    String k = item.key().c_str();
    bool known = k == "wifiPass" || k == "ssid" || k == "city" || k == "lat" || k == "lon" ||
      k == "zone" || k == "qweatherHost" || k == "qweatherKey" ||
      k == "utcOffset" || k == "width" || k == "height" || k == "brightness" ||
      k == "maxMA" || k == "knobEnabled" || k == "columns" || k == "serpentine" || k == "flipX" || k == "flipY" ||
      k == "grb" || k == "schedule" || k == "on" || k == "off" || k == "clock" || k == "date" ||
      k == "weather" || k == "art" || k == "humidity" || k == "airQuality" ||
      k == "pageSeconds" || k == "scrollMs" || k == "mode" || k == "text" || k == "color" || k == "clockColor" || k == "rotation" || k == "theme";
    if (!known) { error = "Unknown field: " + k; return false; }
  }
  #define STR(key, field) if (!d[key].isNull()) { if (!d[key].is<const char*>()) { error = key " must be text"; return false; } c.field = d[key].as<String>(); }
  #define INT(key, field) if (!d[key].isNull()) { if (!d[key].is<int>()) { error = key " must be integer"; return false; } c.field = d[key].as<int>(); }
  #define BOOL(key, field) if (!d[key].isNull()) { if (!d[key].is<bool>()) { error = key " must be boolean"; return false; } c.field = d[key].as<bool>(); }
  STR("ssid", ssid) STR("wifiPass", wifiPass) STR("city", city) STR("zone", zone)
  STR("qweatherHost", qweatherHost) STR("qweatherKey", qweatherKey)
  STR("mode", mode) STR("text", text) STR("color", color)
  STR("clockColor", clockColor)
  STR("theme", theme)
  INT("utcOffset", utcOffset) INT("width", width) INT("height", height)
  INT("brightness", brightness) INT("maxMA", maxMA)
  INT("pageSeconds", pageSeconds) INT("scrollMs", scrollMs)
  BOOL("columns", columns) BOOL("serpentine", serpentine) BOOL("flipX", flipX) BOOL("flipY", flipY)
  BOOL("grb", grb) BOOL("schedule", schedule) BOOL("clock", clock) BOOL("date", date)
  BOOL("weather", weather) BOOL("art", art)
  BOOL("humidity", humidity) BOOL("airQuality", airQuality)
  BOOL("knobEnabled", knobEnabled)
  #undef STR
  #undef INT
  #undef BOOL
  if (!d["rotation"].isUnbound()) {
    if (!d["rotation"].is<JsonArray>() || !d["rotation"].size() || d["rotation"].size() > Rotation::Count) {
      error = "Select 1 to 15 rotation items"; return false;
    }
    uint16_t seen = 0; c.rotationCount = 0;
    for (JsonVariantConst entry : d["rotation"].as<JsonArrayConst>()) {
      if (!entry.is<const char*>()) { error = "Rotation items must be text IDs"; return false; }
      int item = Rotation::fromKey(entry.as<const char*>());
      if (item < 0 || (seen & (1U << item))) { error = "Unknown or duplicate rotation item"; return false; }
      seen |= 1U << item; c.rotation[c.rotationCount++] = uint8_t(item);
    }
    rotationFlags(c);
  } else {
    for (const char* key : {"clock", "date", "weather", "art", "humidity", "airQuality"})
      if (!d[key].isNull()) { legacyRotation(c); break; }
  }
  for (const char* k : {"lat", "lon"}) if (!d[k].isNull() && !d[k].is<double>()) { error = "Coordinates must be numbers"; return false; }
  if (!d["lat"].isNull()) c.lat = d["lat"].as<double>();
  if (!d["lon"].isNull()) c.lon = d["lon"].as<double>();
  if ((!d["on"].isNull() && (!d["on"].is<const char*>() || !PanelLogic::timeMinute(d["on"], c.on))) ||
      (!d["off"].isNull() && (!d["off"].is<const char*>() || !PanelLogic::timeMinute(d["off"], c.off)))) { error = "Time must be HH:MM"; return false; }
  if (c.width < 8 || c.width > 128 || c.height < 8 || c.height > 32 || c.width * c.height > MAX_PIXELS ||
      c.brightness < 1 || c.brightness > 128 || c.maxMA < c.width * c.height + 100 || c.maxMA > 10000 ||
      c.pageSeconds < 3 || c.pageSeconds > 180 || c.scrollMs < 20 || c.scrollMs > 500 ||
      c.utcOffset < -720 || c.utcOffset > 840 || !isfinite(c.lat) || !isfinite(c.lon) ||
      c.lat < -90 || c.lat > 90 || c.lon < -180 || c.lon > 180) { error = "Value outside supported range"; return false; }
  if (c.ssid.length() > 32 || c.wifiPass.length() > 63 || (c.wifiPass.length() && c.wifiPass.length() < 8) ||
      c.city.length() > 96 || c.text.length() > 160 || c.zone.isEmpty() || c.zone.length() > 63) { error = "Text or Wi-Fi password length invalid"; return false; }
  c.qweatherHost.trim(); c.qweatherHost.toLowerCase();
  if (c.qweatherHost.length() > 127 || (!c.qweatherHost.isEmpty() &&
      (!c.qweatherHost.endsWith(".qweatherapi.com") || c.qweatherHost[0] == '.' ||
       c.qweatherHost.indexOf("..") >= 0))) { error = "Use your QWeather API Host domain only"; return false; }
  for (size_t i = 0; i < c.qweatherHost.length(); ++i) {
    uint8_t ch = c.qweatherHost[i];
    if (!(isalnum(ch) || ch == '.' || ch == '-')) {
      error = "API Host must be a qweatherapi.com domain without https:// or path"; return false;
    }
  }
  if (c.qweatherKey.length() > 128) { error = "API Key too long"; return false; }
  for (size_t i = 0; i < c.qweatherKey.length(); ++i) {
    uint8_t ch = c.qweatherKey[i];
    if (ch < 33 || ch > 126) { error = "API Key must not contain spaces or line breaks"; return false; }
  }
  for (size_t i = 0; i < c.zone.length(); ++i) {
    char ch = c.zone[i]; if (!(isalnum(ch) || ch == '/' || ch == '_' || ch == '-' || ch == '+')) { error = "Invalid IANA timezone"; return false; }
  }
  for (size_t i = 0; i < c.text.length(); ++i) if (uint8_t(c.text[i]) < 32 || uint8_t(c.text[i]) > 126) { error = "Use the bitmap uploader for Chinese text"; return false; }
  if (c.color.length() != 7 || c.color[0] != '#') { error = "Color must be #RRGGBB"; return false; }
  for (int i = 1; i < 7; ++i) if (!isxdigit(c.color[i])) { error = "Invalid color"; return false; }
  if (c.clockColor.length() != 7 || c.clockColor[0] != '#') { error = "Clock color must be #RRGGBB"; return false; }
  for (int i = 1; i < 7; ++i) if (!isxdigit(c.clockColor[i])) { error = "Invalid clock color"; return false; }
  if (c.theme != "classic" && c.theme != "miku") { error = "Unknown display theme"; return false; }
  if (c.mode != "auto" && c.mode != "clock" && c.mode != "clockfull" && c.mode != "weather" && c.mode != "text" && c.mode != "art" && c.mode != "rainbow") { error = "Invalid mode"; return false; }
  if (!c.rotationCount || c.rotationCount > Rotation::Count) { error = "Select at least one rotation item"; return false; }
  return true;
}
bool saveConfig() {
  JsonDocument d; configJson(d, true); String raw; serializeJson(d, raw);
  return prefs.putString("config", raw) > 0;
}
void resetDisplayTransition() {
  previousPixelsValid = false; sliding = false; displayedMode = "";
  slideLeft = frameDataLeft = previousDataLeft = 0; clockFace.reset();
}
void initPanel() {
  resetDisplayTransition();
  pixelStrip().clear(); pixelStrip().show();
  pixelStrip().updateType((cfg.grb ? NEO_GRB : NEO_RGB) + NEO_KHZ800);
  pixelStrip().updateLength(cfg.width * cfg.height);
  canvas.reset(new GFXcanvas16(cfg.width, cfg.height));
  panelOK = canvas && canvas->getBuffer() && pixelStrip().numPixels() == cfg.width * cfg.height && pixelStrip().getPixels();
  if (panelOK) { canvas->setTextWrap(false); canvas->setTextSize(1); }
}
void brightnessTick(uint32_t now) {
  if (!cfg.knobEnabled) { knobReady = false; return; }
  if (knobReady && now - lastKnobSample < 40) return;
  lastKnobSample = now;
  uint32_t sum = 0;
  for (int i = 0; i < 8; ++i) sum += analogRead(BRIGHTNESS_PIN);
  int sample = int(sum / 8);
  if (!knobReady) knobFilterQ8 = sample * 256;
  else knobFilterQ8 += (sample * 256 - knobFilterQ8) / 4;
  knobRaw = (knobFilterQ8 + 128) / 256;
  int level = PanelLogic::knobBrightness(knobRaw);
  // Two-level hysteresis suppresses flicker; endpoint positions always take effect.
  if (!knobReady || abs(level - knobLevel) >= 2 || level == 0 || level == 128) knobLevel = level;
  knobReady = true;
  // Knob movement is deliberately never written to flash / Preferences.
}
int requestedBrightness() { return cfg.knobEnabled ? knobLevel : cfg.brightness; }
void loadArt() {
  artWidth = artHeight = 0;
  if (!fsOK) return;
  File f = artStorage().open("/art.bin", "r");
  uint8_t hdr[8];
  if (!f || f.read(hdr, 8) != 8 || memcmp(hdr, "PXA1", 4)) return;
  uint16_t w = hdr[4] | (hdr[5] << 8), h = hdr[6] | (hdr[7] << 8);
  if (!w || w > MAX_ART_WIDTH || h != cfg.height || uint32_t(w) * h > MAX_ART_BYTES || f.size() != 8 + uint32_t(w) * h) return;
  if (f.read(artPixels, w * h) == w * h) { artWidth = w; artHeight = h; }
}
bool displayOn() {
  if (manualPower >= 0) return manualPower == 1;
  tm t; return !cfg.schedule || !localClock(t) || PanelLogic::scheduledOn(t.tm_hour * 60 + t.tm_min, cfg.on, cfg.off);
}
void scheduleTick() {
  tm t;
  if (!cfg.schedule || !localClock(t)) { previousSchedule = -1; return; }
  int state = PanelLogic::scheduledOn(t.tm_hour * 60 + t.tm_min, cfg.on, cfg.off);
  if (previousSchedule >= 0 && state != previousSchedule) manualPower = -1;
  previousSchedule = state;
}
uint16_t rgb565(uint32_t c) { return ((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 31); }
uint16_t textColor() { return rgb565(strtoul(cfg.color.c_str() + 1, nullptr, 16)); }
void scrollingText(const String& s, uint16_t color, uint32_t elapsed, int startX = 0) {
  int textWidth = s.length() * 6 - 1, area = cfg.width - startX;
  int x = textWidth <= area ? startX + (area - textWidth) / 2 :
          startX + area - int((elapsed / cfg.scrollMs) % (textWidth + area + 6));
  canvas->setCursor(x, (cfg.height - 8) / 2); canvas->setTextColor(color); canvas->print(s);
}
bool weatherStale() {
  if (!weatherData.ok) return false;
  time_t now = time(nullptr);
  // Forecast dates are checked separately; crossing midnight does not age a
  // five-minute-old live reading or turn yesterday's array[1] into tomorrow.
  return now - weatherData.fetched > 2 * 3600 || weatherData.fetched - now > 3600;
}
bool airStale() {
  if (!airData.ok) return false;
  time_t now = time(nullptr);
  return now - airData.fetched > 2 * 3600 || airData.fetched - now > 3600;
}
bool airConfigured() { return !cfg.qweatherHost.isEmpty() && !cfg.qweatherKey.isEmpty(); }
struct ForecastSelection {
  int date = 0;
  bool tomorrow = false;
  const ForecastDay* data = nullptr;
};
ForecastSelection selectForecast(bool explicitTomorrow = false) {
  ForecastSelection selected;
  selected.tomorrow = explicitTomorrow;
  tm t;
  if (!localClock(t)) return selected;
  selected.tomorrow = ForecastLogic::tomorrow(t.tm_hour, explicitTomorrow);
  selected.date = ForecastLogic::target({t.tm_year + 1900, t.tm_mon + 1, t.tm_mday}, t.tm_hour, explicitTomorrow);
  int index = ForecastLogic::findIndex(weatherData.forecast, selected.date);
  if (index >= 0) selected.data = &weatherData.forecast[index];
  return selected;
}
String forecastDateText(int date) {
  if (!date) return "";
  char text[11]; snprintf(text, sizeof(text), "%04d-%02d-%02d", date / 10000, date / 100 % 100, date % 100);
  return String(text);
}
bool requiredForecastReady() {
  for (int i = 0; i < cfg.rotationCount; ++i) {
    int item = cfg.rotation[i];
    if ((item == Rotation::Forecast || item == Rotation::Low || item == Rotation::High) && !selectForecast().data) return false;
    if (item == Rotation::Tomorrow && !selectForecast(true).data) return false;
  }
  return true;
}
int weatherCardCount() {
  int count = 0;
  for (int i = 0; i < cfg.rotationCount; ++i) count += Rotation::slots(cfg.rotation[i]);
  return count ? count : 1;
}
int weatherCardAt(int index, int& subcard) {
  subcard = 0;
  for (int i = 0; i < cfg.rotationCount; ++i) if (Rotation::environment(cfg.rotation[i])) {
    int slots = Rotation::slots(cfg.rotation[i]);
    if (index < slots) { subcard = index; return cfg.rotation[i]; }
    index -= slots;
  }
  return Rotation::Temp;
}
bool mikuActive() { return cfg.theme == "miku" && MikuTheme::supported(cfg.width, cfg.height); }
int environmentDataLeft() { return mikuActive() ? MikuTheme::DATA_LEFT : Rotation::dataLeft(cfg.width); }
void environmentWeatherIcon(WeatherSprites::Kind kind, uint32_t now) {
  int top = (cfg.height - 8) / 2;
  if (mikuActive()) {
    MikuTheme::drawHead(*canvas, top, now); MikuTheme::drawWeather(*canvas, top, kind, now);
  } else WeatherSprites::draw(*canvas, Rotation::iconX(cfg.width), top, kind, now);
}
void environmentMetricIcon(EnvironmentSprites::Kind kind, uint32_t now, uint32_t color) {
  int top = (cfg.height - 8) / 2;
  if (mikuActive()) {
    MikuTheme::drawHead(*canvas, top, now);
    MikuTheme::drawEnvironment(*canvas, top, kind, now, color);
  } else EnvironmentSprites::draw(*canvas, Rotation::iconX(cfg.width), top, kind, now);
}
void clearThemeMini() {
  canvas->fillRect(MikuTheme::DATA_LEFT, (cfg.height - 8) / 2,
                   MikuTheme::VALUE_LEFT - MikuTheme::DATA_LEFT, 7, 0);
}
void weatherCaption(const char* text, uint16_t color, int left = -1,
                    MikuTheme::Caption style = MikuTheme::Caption::Plain) {
  if (left < 0) {
    left = environmentDataLeft();
    if (mikuActive()) {
      left = MikuTheme::captionLeft(cfg.width, WeatherText::width(text));
      if (left == MikuTheme::DATA_LEFT) clearThemeMini(); // Long values take the full right side.
    }
  }
  frameDataLeft = left;
  int available = cfg.width - left;
  if (available < 3) return;
  int padding = (available - WeatherText::width(text)) / 2;
  int x = left + (padding > 0 ? padding : 0);
  if (mikuActive()) MikuTheme::drawCaption(*canvas, text, x, (cfg.height - 5) / 2, color, available, style);
  else WeatherText::draw(*canvas, text, x, (cfg.height - 5) / 2, color, available);
}
void weatherTemperature(double value, uint16_t color, int arrow = 0) {
  char text[12] = "--C";
  if (isfinite(value) && value >= -99 && value <= 99)
    snprintf(text, sizeof(text), "%dC", int(lround(value)));
  if (arrow && mikuActive()) {
    char marked[12]; snprintf(marked, sizeof(marked), "%c%s", arrow < 0 ? 'L' : 'H', text);
    weatherCaption(marked, color);
  } else if (arrow && cfg.width >= 28) {
    int y = (cfg.height - 5) / 2, x = Rotation::iconX(cfg.width);
    canvas->drawFastVLine(x + 10, y, 5, color);
    int tip = arrow > 0 ? y : y + 4;
    canvas->drawPixel(x + 9, tip + (arrow > 0 ? 1 : -1), color);
    canvas->drawPixel(x + 11, tip + (arrow > 0 ? 1 : -1), color);
    weatherCaption(text, color, x + 13);
  } else weatherCaption(text, color, -1, !weatherStale() ? MikuTheme::Caption::Temperature : MikuTheme::Caption::Plain);
}
String renderEnvironment(int item, uint32_t now, uint32_t elapsed) {
  frameDataLeft = environmentDataLeft();
  bool daily = item == Rotation::Forecast || item == Rotation::Low || item == Rotation::High || item == Rotation::Tomorrow;
  if (mikuActive() && !daily) MikuTheme::drawAccents(*canvas, cfg.height, now);
  String key = "weather:" + String(Rotation::KEYS[item]);
  char text[12];
  if (item == Rotation::Temp) {
    environmentWeatherIcon(weatherData.ok ? WeatherSprites::fromCode(weatherData.code) : WeatherSprites::Kind::Unknown, now);
    if (!weatherData.ok) { weatherCaption("WAIT", rgb565(0xaac8e8)); return key + ":wait"; }
    bool stale = weatherStale();
    weatherTemperature(weatherData.temp, rgb565(stale ? 0xffae49 : 0x69ffe1));
    return stale ? key + ":old" : key;
  }
  if (item == Rotation::Forecast || item == Rotation::Low || item == Rotation::High || item == Rotation::Tomorrow) {
    ForecastSelection selected = selectForecast(item == Rotation::Tomorrow);
    int detail = item == Rotation::Tomorrow ? int(elapsed / WEATHER_CARD_MS % 3) :
      item == Rotation::Low ? 1 : item == Rotation::High ? 2 : 0;
    bool title = elapsed % WEATHER_CARD_MS < ForecastLogic::TITLE_MS;
    uint16_t dayColor = rgb565(selected.tomorrow ? 0xffc45c : 0x69ffe1);
    environmentWeatherIcon(selected.data ? WeatherSprites::fromCode(selected.data->code) : WeatherSprites::Kind::Unknown, now);
    if (!selected.date) { weatherCaption("TIME", rgb565(0xffae49)); return key + ":time"; }
    int left = environmentDataLeft();
    if (cfg.width > left) canvas->drawFastHLine(left, cfg.height - 1, cfg.width - left, dayColor);
    key += ":" + String(selected.date) + ":" + String(detail);
    if (title) {
      if (mikuActive()) clearThemeMini();
      ForecastText::draw(*canvas, selected.tomorrow, left, cfg.width, cfg.height, dayColor);
      return key + ":title";
    }
    if (!weatherData.ok || !selected.data) {
      weatherCaption("WAIT", rgb565(0xaac8e8)); return key + ":wait";
    }
    if (weatherStale()) { weatherCaption("OLD", rgb565(0xffae49)); return key + ":old"; }
    if (detail == 0) weatherCaption(WeatherSprites::label(WeatherSprites::fromCode(selected.data->code)), rgb565(0xf0d8ff));
    else if (detail == 1) weatherTemperature(selected.data->low, rgb565(0x58b8ff), -1);
    else weatherTemperature(selected.data->high, rgb565(0xff9858), 1);
    return key + ":value";
  }
  if (item == Rotation::Humidity) {
    environmentMetricIcon(EnvironmentSprites::Kind::Humidity, now, 0x42d9ff);
    bool stale = weatherStale();
    strlcpy(text, stale ? "OLD" : "--%", sizeof(text));
    if (weatherData.ok && weatherData.humidityValid && !stale)
      snprintf(text, sizeof(text), "%d%%", int(lround(weatherData.humidity)));
    weatherCaption(text, rgb565(stale ? 0xffae49 : 0x42d9ff), -1,
      stale ? MikuTheme::Caption::Plain : MikuTheme::Caption::Humidity);
    return stale ? key + ":old" : key;
  }
  if (!airConfigured()) {
    environmentWeatherIcon(WeatherSprites::Kind::Unknown, now);
    weatherCaption("KEY", rgb565(0xffae49)); return key + ":key";
  }
  bool stale = airStale();
  uint32_t color = airData.aqiValid && !stale ? AirQuality::color(airData.aqi) : 0xaac8e8;
  if (!airData.ok || stale) {
    environmentWeatherIcon(WeatherSprites::Kind::Unknown, now);
    weatherCaption(stale ? "OLD" : "WAIT", rgb565(stale ? 0xffae49 : color));
  } else {
    auto kind = item == Rotation::Pm25 ? EnvironmentSprites::Kind::Particles :
      EnvironmentSprites::airKind(airData.aqiValid ? AirQuality::level(airData.aqi) : 1);
    if (item != Rotation::Pm25 && !airData.aqiValid)
      environmentWeatherIcon(WeatherSprites::Kind::Unknown, now);
    else environmentMetricIcon(kind, now, item == Rotation::Pm25 ? 0xcc8cff : color);
    if (item == Rotation::Aqi) {
      strlcpy(text, "A--", sizeof(text));
      if (airData.aqiValid) snprintf(text, sizeof(text), "A%d", airData.aqi);
      weatherCaption(text, rgb565(color), -1, MikuTheme::Caption::Aqi);
    } else if (item == Rotation::AirLevel) {
      weatherCaption(airData.aqiValid ? AirQuality::label(airData.aqi) : "WAIT", rgb565(color));
    } else {
      strlcpy(text, "P--", sizeof(text));
      if (airData.pm25Valid) {
        if (airData.pm25 < 99.95) snprintf(text, sizeof(text), "P%.1f", airData.pm25);
        else snprintf(text, sizeof(text), "P%d", int(lround(airData.pm25)));
      }
      weatherCaption(text, rgb565(0xcc8cff), -1, MikuTheme::Caption::Particles);
    }
  }
  return stale ? key + ":old" : key;
}
String renderWeather(uint32_t elapsed, uint32_t now) {
  int subcard = 0;
  int item = weatherCardAt((elapsed / WEATHER_CARD_MS) % weatherCardCount(), subcard);
  return renderEnvironment(item, now, uint32_t(subcard) * WEATHER_CARD_MS + elapsed % WEATHER_CARD_MS);
}
void renderArt(uint32_t elapsed) {
  if (!artWidth || artHeight != cfg.height) { scrollingText(cfg.text, textColor(), elapsed); return; }
  int start = artWidth <= cfg.width ? (cfg.width - artWidth) / 2 : cfg.width - int((elapsed / cfg.scrollMs) % (artWidth + cfg.width + 4));
  for (int y = 0; y < cfg.height; ++y) for (int x = 0; x < cfg.width; ++x) {
    int ax = x - start; if (ax < 0 || ax >= artWidth) continue;
    uint8_t p = artPixels[y * artWidth + ax];
    uint32_t rgb = (uint32_t((p >> 5) * 255 / 7) << 16) | (uint32_t(((p >> 2) & 7) * 255 / 7) << 8) | ((p & 3) * 255 / 3);
    canvas->drawPixel(x, y, rgb565(rgb));
  }
}
void pushFrame() {
  uint32_t sum = 0;
  uint16_t* buf = canvas->getBuffer();
  for (int i = 0; i < cfg.width * cfg.height; ++i) {
    uint16_t p = buf[i]; sum += ((p >> 11) * 255 / 31) + (((p >> 5) & 63) * 255 / 63) + ((p & 31) * 255 / 31);
  }
  effectiveBrightness = PanelLogic::limitedBrightness(sum, cfg.width * cfg.height, requestedBrightness(), cfg.maxMA);
  for (int y = 0; y < cfg.height; ++y) for (int x = 0; x < cfg.width; ++x) {
    uint16_t p = buf[y * cfg.width + x];
    uint8_t r = (p >> 11) * 255 / 31, g = ((p >> 5) & 63) * 255 / 63, b = (p & 31) * 255 / 31;
    int i = PanelLogic::pixelIndex(x, y, cfg.width, cfg.height, cfg.columns, cfg.serpentine, cfg.flipX, cfg.flipY);
    pixelStrip().setPixelColor(i, uint32_t(r) * effectiveBrightness / 255, uint32_t(g) * effectiveBrightness / 255, uint32_t(b) * effectiveBrightness / 255);
  }
  pixelStrip().show();
}
void applyVerticalTransition(const String& mode, uint32_t now) {
  uint16_t* buf = canvas->getBuffer();
  size_t bytes = size_t(cfg.width) * cfg.height * sizeof(uint16_t);
  if (previousPixelsValid && mode != displayedMode) {
    // Snapshot the actual visible frame, including an interrupted transition.
    memcpy(outgoingPixels, previousPixels, bytes);
    // Within the environment interface, preserve the live animated icon region.
    slideLeft = mode.startsWith("weather:") && displayedMode.startsWith("weather:") &&
      cfg.width > environmentDataLeft() ? (frameDataLeft < previousDataLeft ? frameDataLeft : previousDataLeft) : 0;
    slideStart = now; sliding = true;
  }
  displayedMode = mode;
  if (sliding) {
    int offset = PanelLogic::slideRows(now - slideStart, TRANSITION_MS, cfg.height);
    if (offset >= cfg.height) sliding = false;
    else {
      // Read incoming rows before they can be overwritten by composing bottom-up.
      for (int y = cfg.height - 1; y >= 0; --y) {
        int incomingY = y + offset - cfg.height;
        const uint16_t* row = incomingY >= 0 ? buf + incomingY * cfg.width :
            outgoingPixels + (y + offset) * cfg.width;
        memmove(buf + y * cfg.width + slideLeft, row + slideLeft,
                size_t(cfg.width - slideLeft) * sizeof(uint16_t));
      }
    }
  }
  memcpy(previousPixels, buf, bytes); previousPixelsValid = true;
  previousDataLeft = frameDataLeft;
}
void render(uint32_t now) {
  if (!panelOK || now - lastFrame < 33) return;
  lastFrame = now; canvas->fillScreen(0);
  frameDataLeft = environmentDataLeft();
  if (!displayOn()) { resetDisplayTransition(); pushFrame(); return; }
  uint32_t elapsed = now - pageStart;
  if (testUntil && int32_t(testUntil - now) > 0) {
    resetDisplayTransition();
    // Logical corners: red TL, green TR, blue BL, white BR; moving dim dot.
    canvas->drawPixel(0, 0, 0xf800); canvas->drawPixel(cfg.width - 1, 0, 0x07e0);
    canvas->drawPixel(0, cfg.height - 1, 0x001f); canvas->drawPixel(cfg.width - 1, cfg.height - 1, 0xffff);
    int dot = (now / 120) % (cfg.width * cfg.height);
    canvas->drawPixel(dot % cfg.width, dot / cfg.width, 0x7bef); pushFrame(); return;
  }
  String mode = cfg.mode;
  int environmentItem = -1;
  if (mode == "auto") {
    int count = cfg.rotationCount;
    int item = cfg.rotation[page % count];
    uint32_t pageDuration = Rotation::dwellMs(item, cfg.pageSeconds);
    if (elapsed >= pageDuration) { page = (page + 1) % count; pageStart = now; elapsed = 0; }
    item = cfg.rotation[page % count];
    if (Rotation::environment(item)) { mode = "weather"; environmentItem = item; }
    else mode = Rotation::KEYS[item];
  }
  String frameKey = mode;
  tm t; char s[32];
  if ((mode != "clock" && mode != "clockfull") || mode != displayedMode) clockFace.reset();
  if (mode == "clock" || mode == "clockfull") {
    bool valid = localClock(t);
    bool themed = mikuActive(), avatar = themed && mode == "clock";
    if (avatar) {
      MikuTheme::drawHead(*canvas, (cfg.height - 8) / 2, now);
      MikuTheme::drawAccents(*canvas, cfg.height, now);
    }
    clockFace.draw(*canvas, avatar ? cfg.width - MikuTheme::DATA_LEFT : cfg.width,
      cfg.height, valid ? t.tm_hour : 0, valid ? t.tm_min : 0, valid ? t.tm_sec : 0,
      valid, now, !valid ? 0xfd20 : themed ? rgb565(MikuTheme::CREAM) :
        rgb565(strtoul(cfg.clockColor.c_str() + 1, nullptr, 16)),
      avatar ? 4 : 0, avatar ? MikuTheme::DATA_LEFT : 0,
      themed ? rgb565(MikuTheme::RED) : 0, themed ? rgb565(MikuTheme::BLUE) : 0,
      themed ? rgb565(MikuTheme::CYAN) : 0);
    if (themed && !avatar) MikuTheme::drawBeat(*canvas, cfg.width, cfg.height, now);
  } else if (mode == "date") {
    if (localClock(t)) { strftime(s, sizeof(s), "%m-%d %a", &t); scrollingText(s, textColor(), elapsed); }
    else scrollingText("SYNC TIME", 0xfd20, elapsed);
  } else if (mode == "weather") frameKey = environmentItem >= 0 ? renderEnvironment(environmentItem, now, elapsed) : renderWeather(elapsed, now);
  else if (mode == "text") scrollingText(cfg.text, textColor(), elapsed);
  else if (mode == "art") renderArt(elapsed);
  else if (mode == "rainbow") {
    for (int y = 0; y < cfg.height; ++y) for (int x = 0; x < cfg.width; ++x)
      canvas->drawPixel(x, y, rgb565(Adafruit_NeoPixel::ColorHSV(uint16_t(now * 12 + x * 1600 + y * 900))));
  }
  applyVerticalTransition(frameKey, now);
  pushFrame();
}

bool environmentJson(const String& url, JsonDocument& document, char* message, size_t capacity,
                     const char* service, const char* airKey = nullptr) {
  // Calls are sequential: only one TLS connection / response lives at a time.
  WiFiClientSecure client;
  size_t bundleSize = uintptr_t(HTTPS_ROOT_BUNDLE_END) - uintptr_t(HTTPS_ROOT_BUNDLE_START);
  client.setCACertBundle(HTTPS_ROOT_BUNDLE_START, bundleSize);
  int hostEnd = url.indexOf('/', 8);
  String host = hostEnd < 0 ? url.substring(8) : url.substring(8, hostEnd);
  IPAddress resolved;
  if (!WiFi.hostByName(host.c_str(), resolved)) {
    snprintf(message, capacity, "%s DNS failed: check Host / Wi-Fi DNS", service); return false;
  }
  client.setHandshakeTimeout(15);
  HTTPClient http; http.setConnectTimeout(10000); http.setTimeout(10000);
  http.useHTTP10(airKey == nullptr);  // Plain weather stream; air sink also decodes HTTP/1.1 framing.
  if (!http.begin(client, url)) {
    snprintf(message, capacity, "%s HTTPS initialization failed", service); return false;
  }
  const char* responseHeaders[] = {"Content-Encoding"};
  if (airKey) {
    http.addHeader("X-QW-Api-Key", airKey);
    http.addHeader("Accept-Encoding", "gzip");
    http.collectHeaders(responseHeaders, 1);
  }
  int code = http.GET();
  bool ok = false;
  if (code < 0) {
    char tlsMessage[64] = {};
    int tlsError = client.lastError(tlsMessage, sizeof(tlsMessage));
    if (tlsError) snprintf(message, capacity, "%s connection %d; TLS %d: %.40s", service, code, tlsError, tlsMessage);
    else snprintf(message, capacity, "%s connection %d: TCP / timeout / Wi-Fi", service, code);
  } else if (code != 200) snprintf(message, capacity, "%s HTTP %d", service, code);
  else if (airKey) {
    int declaredSize = http.getSize();
    AirResponse::Sink body(declaredSize);
    int received = 0;
    if (!body.bytes) snprintf(message, capacity, "Air body allocation failed; heap=%lu", (unsigned long)ESP.getFreeHeap());
    else if (declaredSize > int(AirResponse::COMPRESSED_LIMIT))
      snprintf(message, capacity, "Air body exceeds %u bytes", unsigned(AirResponse::COMPRESSED_LIMIT));
    else if ((received = http.writeToStream(&body)) < 0 || body.allocationFailed || body.overflow || !body.size ||
             (declaredSize >= 0 && body.size != size_t(declaredSize))) {
      if (body.allocationFailed)
        snprintf(message, capacity, "Air body growth failed: free=%u largest=%u",
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
                 unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
      else snprintf(message, capacity, "Air body incomplete: rc=%d bytes=%u/%d overflow=%d", received,
                    unsigned(body.size), declaredSize, int(body.overflow));
    }
    else {
      String encoding = http.header("Content-Encoding"); encoding.trim(); encoding.toLowerCase();
      // The complete, transfer-decoded body is local now. Release TLS buffers
      // before allocating the inflater, uncompressed JSON and JSON document.
      http.end();
      std::unique_ptr<uint8_t[]> inflated;
      const uint8_t* data = body.bytes.get(); size_t length = body.size;
      bool gzip = encoding == "gzip" || (length > 1 && data[0] == 0x1f && data[1] == 0x8b);
      bool decoded = encoding.isEmpty() || encoding == "identity" || encoding == "gzip";
      if (!decoded) snprintf(message, capacity, "Air unsupported Content-Encoding: %.24s", encoding.c_str());
      else if (gzip) {
        size_t plainLength = 0;
        decoded = AirResponse::gunzip(data, length, inflated, plainLength, message, capacity);
        data = inflated.get(); length = plainLength;
        if (decoded) body.bytes.reset();
      }
      if (decoded) {
        JsonDocument filter;
        filter["metadata"]["attributions"] = true;
        filter["indexes"][0]["code"] = true; filter["indexes"][0]["aqi"] = true;
        filter["pollutants"][0]["code"] = true; filter["pollutants"][0]["concentration"] = true;
        auto error = deserializeJson(document, data, length, DeserializationOption::Filter(filter));
        ok = !error;
        if (error) snprintf(message, capacity, "Air JSON: %s", error.c_str());
      }
    }
  } else {
    auto error = deserializeJson(document, http.getStream());
    ok = !error;
    if (error) snprintf(message, capacity, "%s JSON: %s", service, error.c_str());
  }
  http.end();
  return ok;
}
bool environmentNumber(JsonVariantConst value, double& output, double minimum, double maximum) {
  if (!value.is<double>()) return false;  // Reject null / strings / booleans, not just bad ranges.
  double number = value.as<double>();
  if (!isfinite(number) || number < minimum || number > maximum) return false;
  output = number; return true;
}
void weatherWorker(void*) {
  WeatherRequest req;
  for (;;) {
    if (xQueueReceive(weatherRequests, &req, portMAX_DELAY) != pdTRUE) continue;
    WeatherResult result = {}; result.generation = req.generation; result.airRequested = req.fetchAir;
    if (WiFi.status() != WL_CONNECTED) snprintf(result.error, sizeof(result.error), "Wi-Fi disconnected");
    else if (!clockReady()) snprintf(result.error, sizeof(result.error), "Waiting for automatic time sync");
    else {
      String zone(req.zone); zone.replace("+", "%2B");
      String coordinates = "latitude=" + String(req.lat, 5) + "&longitude=" + String(req.lon, 5);
      String url = "https://api.open-meteo.com/v1/forecast?" + coordinates +
        "&current=temperature_2m,relative_humidity_2m,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=3&timezone=" + zone;
      {
        JsonDocument d;
        if (environmentJson(url, d, result.error, sizeof(result.error), "Weather")) {
          if (environmentNumber(d["current"]["temperature_2m"], result.temp, -99, 99) &&
              d["current"]["weather_code"].is<int>()) {
            result.code = d["current"]["weather_code"];
            result.humidityValid = environmentNumber(d["current"]["relative_humidity_2m"], result.humidity, 0, 100);
            for (int i = 0; i < ForecastLogic::DAYS; ++i) {
              ForecastDay& day = result.forecast[i];
              day.date = ForecastLogic::parseDate(d["daily"]["time"][i].as<const char*>());
              day.valid = day.date && d["daily"]["weather_code"][i].is<int>() &&
                environmentNumber(d["daily"]["temperature_2m_min"][i], day.low, -99, 99) &&
                environmentNumber(d["daily"]["temperature_2m_max"][i], day.high, -99, 99) && day.low <= day.high;
              if (day.valid) day.code = d["daily"]["weather_code"][i];
            }
            result.ok = true; result.fetched = time(nullptr);
          } else snprintf(result.error, sizeof(result.error), "Weather current JSON incomplete / invalid");
        }
      }
      // A failed air endpoint never discards successful weather/humidity, or vice versa.
      if (req.fetchAir) {
        JsonDocument d;
        String airUrl = "https://" + String(req.airHost) + "/airquality/v1/current/" +
          String(req.lat, 2) + "/" + String(req.lon, 2) + "?lang=zh";
        if (environmentJson(airUrl, d, result.air.error, sizeof(result.air.error), "Air quality", req.airKey)) {
          // Select the exact Chinese AQI. The array can start with foreign AQI or QAQI.
          for (JsonObjectConst index : d["indexes"].as<JsonArrayConst>()) {
            if (strcmp(index["code"] | "", "cn-mee") != 0) continue;
            double aqi = 0;
            result.air.aqiValid = environmentNumber(index["aqi"], aqi, 0, 999);
            if (result.air.aqiValid) result.air.aqi = int(lround(aqi));
            break;
          }
          for (JsonObjectConst pollutant : d["pollutants"].as<JsonArrayConst>()) {
            const char* code = pollutant["code"] | "";
            const char* unit = pollutant["concentration"]["unit"] | "";
            if (strcmp(unit, "μg/m3") != 0 && strcmp(unit, "µg/m3") != 0 && strcmp(unit, "ug/m3") != 0 &&
                strcmp(unit, "μg/m³") != 0 && strcmp(unit, "µg/m³") != 0 && strcmp(unit, "ug/m³") != 0) continue;
            if (strcmp(code, "pm2p5") == 0)
              result.air.pm25Valid = environmentNumber(pollutant["concentration"]["value"], result.air.pm25, 0, 9999);
            else if (strcmp(code, "pm10") == 0)
              result.air.pm10Valid = environmentNumber(pollutant["concentration"]["value"], result.air.pm10, 0, 9999);
          }
          bool attributionOK = true;
          for (JsonVariantConst item : d["metadata"]["attributions"].as<JsonArrayConst>()) {
            const char* text = item.as<const char*>();
            if (!text || strlen(text) + strlen(result.air.attributions) + 2 >= sizeof(result.air.attributions)) {
              attributionOK = false; break;
            }
            if (result.air.attributions[0]) strlcat(result.air.attributions, "\n", sizeof(result.air.attributions));
            strlcat(result.air.attributions, text, sizeof(result.air.attributions));
          }
          if (result.air.aqiValid && attributionOK && result.air.attributions[0]) {
            result.air.ok = true; result.air.fetched = time(nullptr);
          } else snprintf(result.air.error, sizeof(result.air.error),
                          "No valid cn-mee AQI / attribution; check China coverage");
        }
      }
    }
    if (req.fetchAir && !result.air.ok && !result.air.error[0])
      strlcpy(result.air.error, result.error, sizeof(result.air.error));
    xQueueOverwrite(weatherResults, &result);
  }
}
bool requestWeather() {
  if (weatherBusy || !weatherRequests || WiFi.status() != WL_CONNECTED || !clockReady()) return false;
  WeatherRequest r = {}; r.lat = cfg.lat; r.lon = cfg.lon; r.generation = weatherGeneration;
  r.fetchAir = cfg.airQuality && airConfigured();
  strlcpy(r.airHost, cfg.qweatherHost.c_str(), sizeof(r.airHost));
  strlcpy(r.airKey, cfg.qweatherKey.c_str(), sizeof(r.airKey));
  strlcpy(r.zone, cfg.zone.c_str(), sizeof(r.zone));
  weatherBusy = xQueueSend(weatherRequests, &r, 0) == pdTRUE;
  if (weatherBusy) { lastWeatherAttempt = millis(); refreshRequested = false; manualRefreshRequested = false; }
  return weatherBusy;
}
void status() {
  if (!authenticated()) return;
  JsonDocument d; d["connected"] = WiFi.status() == WL_CONNECTED;
  d["ip"] = WiFi.localIP().toString(); d["ap"] = apName; d["apIp"] = WiFi.softAPIP().toString();
  d["on"] = displayOn(); d["manualPower"] = manualPower; d["effectiveBrightness"] = effectiveBrightness;
  d["brightnessSource"] = cfg.knobEnabled ? "knob" : "web";
  d["requestedBrightness"] = requestedBrightness();
  d["knobRaw"] = knobRaw; d["knobPin"] = BRIGHTNESS_PIN;
  d["heap"] = ESP.getFreeHeap(); d["uptime"] = millis() / 1000;
  d["minHeap"] = ESP.getMinFreeHeap();
  d["largestHeapBlock"] = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  d["panelOK"] = panelOK; d["fsOK"] = fsOK; d["weatherWorker"] = weatherRequests != nullptr;
  d["storageError"] = artStorage().error();
  d["artWidth"] = artWidth; d["artHeight"] = artHeight;
  tm t; bool synced = localClock(t); char clock[32] = "Not synchronized";
  if (synced) strftime(clock, sizeof(clock), "%Y-%m-%d %H:%M:%S", &t);
  d["time"] = clock; d["timeValid"] = synced; d["weatherBusy"] = weatherBusy;
  d["autoTimeState"] = synced ? "ready" : WiFi.status() == WL_CONNECTED ? "ntp" : "wifi";
  d["refreshPending"] = refreshRequested;
  d["environmentEnabled"] = cfg.weather || cfg.mode == "weather" || manualRefreshRequested || weatherBusy;
  auto w = d["weather"].to<JsonObject>();
  w["valid"] = weatherData.ok; w["temp"] = weatherData.temp; w["code"] = weatherData.code;
  ForecastSelection selected = selectForecast(), tomorrow = selectForecast(true);
  w["forecastValid"] = weatherData.ok && selected.data;
  w["forecastTomorrow"] = selected.tomorrow;
  w["forecastLabel"] = selected.tomorrow ? "明日预报" : "今日预报";
  w["forecastReady"] = requiredForecastReady(); w["switchHour"] = ForecastLogic::SWITCH_HOUR;
  w["day"] = forecastDateText(selected.date); w["error"] = weatherData.error;
  if (weatherData.ok && selected.data) {
    w["low"] = selected.data->low; w["high"] = selected.data->high; w["dailyCode"] = selected.data->code;
  }
  auto nextDay = w["tomorrow"].to<JsonObject>();
  nextDay["valid"] = weatherData.ok && tomorrow.data;
  nextDay["date"] = forecastDateText(tomorrow.date);
  if (weatherData.ok && tomorrow.data) {
    nextDay["low"] = tomorrow.data->low; nextDay["high"] = tomorrow.data->high; nextDay["code"] = tomorrow.data->code;
  }
  w["ageSeconds"] = weatherData.ok ? int64_t(time(nullptr) - weatherData.fetched) : -1;
  w["stale"] = weatherStale();
  w["humidityValid"] = weatherData.ok && weatherData.humidityValid;
  if (weatherData.ok && weatherData.humidityValid) w["humidity"] = weatherData.humidity;
  auto a = d["airQuality"].to<JsonObject>();
  a["enabled"] = cfg.airQuality; a["configured"] = airConfigured(); a["valid"] = airData.ok; a["stale"] = airStale();
  a["standard"] = "中国 AQI / HJ 633-2026"; a["indexCode"] = "cn-mee"; a["source"] = "和风天气";
  a["aqiValid"] = airData.ok && airData.aqiValid;
  a["pm25Valid"] = airData.ok && airData.pm25Valid; a["pm10Valid"] = airData.ok && airData.pm10Valid;
  if (airData.ok && airData.aqiValid) {
    a["aqi"] = airData.aqi; a["level"] = AirQuality::level(airData.aqi);
    a["label"] = AirQuality::description(airData.aqi);
  }
  if (airData.ok && airData.pm25Valid) a["pm25"] = airData.pm25;
  if (airData.ok && airData.pm10Valid) a["pm10"] = airData.pm10;
  a["error"] = airData.error; a["fetchedAt"] = int64_t(airData.fetched);
  a["attributions"] = airData.attributions;
  a["ageSeconds"] = airData.ok ? int64_t(time(nullptr) - airData.fetched) : -1;
  d["weatherCardCount"] = weatherCardCount();
  jsonResponse(200, d);
}
bool bodyJson(JsonDocument& d) {
  if (server.arg("plain").length() > 4096) { reply(413, "JSON body too large"); return false; }
  auto e = deserializeJson(d, server.arg("plain"));
  if (e || !d.is<JsonObject>()) { reply(400, "Invalid JSON object"); return false; }
  return true;
}
void uploadArt() {
  HTTPUpload& u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    uploadAuthorized = server.authenticate("admin", devicePass.c_str()) && server.header("X-PixelDesk") == "1";
    uploadOK = false; uploadBytes = 0; uploadError = "Invalid bitmap upload";
    if (uploadFile) uploadFile.close();
    if (!uploadAuthorized) return;
    if (!fsOK) { uploadError = "Art storage unavailable; initialize it in Custom settings"; return; }
    uploadWidth = server.arg("w").toInt(); uploadHeight = server.arg("h").toInt();
    if (!uploadWidth || uploadWidth > MAX_ART_WIDTH || uploadHeight != cfg.height || uint32_t(uploadWidth) * uploadHeight > MAX_ART_BYTES) return;
    uploadFile = artStorage().open("/art.tmp", "w");
    if (!uploadFile) { uploadError = "Cannot write flash"; return; }
    uint8_t hdr[8] = {'P','X','A','1',uint8_t(uploadWidth),uint8_t(uploadWidth >> 8),uint8_t(uploadHeight),uint8_t(uploadHeight >> 8)};
    uploadOK = uploadFile.write(hdr, 8) == 8;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (!uploadAuthorized || !uploadFile || !uploadOK) return;
    uploadBytes += u.currentSize;
    if (uploadBytes > uint32_t(uploadWidth) * uploadHeight || uploadFile.write(u.buf, u.currentSize) != u.currentSize) uploadOK = false;
  } else if (u.status == UPLOAD_FILE_END) {
    if (uploadFile) { uploadFile.flush(); uploadFile.close(); }
    uploadOK = uploadAuthorized && uploadOK && uploadBytes == uint32_t(uploadWidth) * uploadHeight;
    // LittleFS rename atomically replaces existing file; old art survives failed uploads.
    if (uploadOK) uploadOK = artStorage().rename("/art.tmp", "/art.bin");
    if (uploadOK) { loadArt(); pageStart = millis(); }
    else if (uploadAuthorized && fsOK) artStorage().remove("/art.tmp");
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) uploadFile.close(); uploadOK = false;
    if (uploadAuthorized && fsOK) artStorage().remove("/art.tmp");
  }
}
void setupRoutes() {
  const char* headers[] = {"X-PixelDesk"}; server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [] {
    if (!authenticated()) return;
    server.sendHeader("Cache-Control", "no-store"); server.send_P(200, "text/html; charset=utf-8", WEB_UI);
  });
  server.on("/api/status", HTTP_GET, status);
  server.on("/api/frame", HTTP_GET, [] {
    if (!authenticated()) return;
    if (!panelOK) { reply(503, "Panel buffer unavailable"); return; }
    uint8_t frame[2 + MAX_PIXELS]; frame[0] = cfg.width; frame[1] = cfg.height;
    uint16_t* buf = canvas->getBuffer();
    for (int i = 0; i < cfg.width * cfg.height; ++i) {
      uint16_t p = buf[i];
      frame[i + 2] = ((p >> 8) & 0xe0) | ((p >> 6) & 0x1c) | ((p >> 3) & 3);
    }
    size_t len = 2 + cfg.width * cfg.height;
    server.sendHeader("Cache-Control", "no-store"); server.setContentLength(len);
    server.send(200, "application/octet-stream", ""); server.sendContent((const char*)frame, len);
  });
  server.on("/api/config", HTTP_GET, [] {
    if (!authenticated()) return;
    JsonDocument d; configJson(d); d["hasWifiPassword"] = !cfg.wifiPass.isEmpty();
    d["hasAirKey"] = !cfg.qweatherKey.isEmpty(); jsonResponse(200, d);
  });
  server.on("/api/config", HTTP_POST, [] {
    if (!authenticated(true)) return;
    JsonDocument d; if (!bodyJson(d)) return;
    Config next = cfg; String error;
    if (!mergeConfig(d, next, error)) { reply(400, error); return; }
    bool wifiChanged = next.ssid != cfg.ssid || next.wifiPass != cfg.wifiPass;
    bool timezoneChanged = next.utcOffset != cfg.utcOffset;
    bool hardwareChanged = next.width != cfg.width || next.height != cfg.height || next.grb != cfg.grb;
    bool locationChanged = next.lat != cfg.lat || next.lon != cfg.lon || next.zone != cfg.zone;
    bool airEnabled = next.airQuality && !cfg.airQuality;
    bool airCredentialsChanged = next.qweatherHost != cfg.qweatherHost || next.qweatherKey != cfg.qweatherKey;
    bool weatherEnabled = (next.weather && !cfg.weather) || (next.mode == "weather" && cfg.mode != "weather");
    Config old = cfg; cfg = next;
    if (!saveConfig()) { cfg = old; reply(500, "Could not save settings"); return; }
    if (old.theme != cfg.theme) resetDisplayTransition();
    if (hardwareChanged) { initPanel(); loadArt(); }
    if (locationChanged) { ++weatherGeneration; weatherData = {}; airData = {}; lastWeatherAttempt = 0; }
    else if (airCredentialsChanged) { ++weatherGeneration; airData = {}; lastWeatherAttempt = 0; }
    else if (airEnabled) lastWeatherAttempt = 0;
    if (locationChanged || airCredentialsChanged || airEnabled || weatherEnabled || wifiChanged)
      refreshRequested = true;
    if (timezoneChanged) configureTime();
    manualPower = -1; previousSchedule = -1; page = 0; pageStart = millis(); testUntil = 0;
    if (wifiChanged) wifiChangeAt = millis() + 800;
    reply(200, "Saved");
  });
  server.on("/api/power", HTTP_POST, [] {
    if (!authenticated(true)) return;
    JsonDocument d; if (!bodyJson(d)) return;
    String mode = d["state"] | "";
    if (mode == "auto") manualPower = -1; else if (mode == "on") manualPower = 1;
    else if (mode == "off") manualPower = 0; else { reply(400, "state: auto/on/off"); return; }
    reply(200, "Power updated");
  });
  server.on("/api/weather/refresh", HTTP_POST, [] {
    if (!authenticated(true)) return;
    if (lastWeatherAttempt && millis() - lastWeatherAttempt < 60000) { reply(429, "Wait at least 60 seconds"); return; }
    if (!weatherRequests) { reply(503, "Weather worker unavailable"); return; }
    refreshRequested = true;
    manualRefreshRequested = true;
    reply(202, !clockReady() ? "Queued: waiting for automatic time sync" :
               WiFi.status() != WL_CONNECTED ? "Queued: waiting for Wi-Fi" : "Queued");
  });
  server.on("/api/time", HTTP_POST, [] {
    if (!authenticated(true)) return;
    JsonDocument d; if (!bodyJson(d)) return;
    int64_t epoch = d["epoch"] | int64_t(0);
    if (epoch < 1704067200LL || epoch > 4102444800LL) { reply(400, "Invalid epoch seconds"); return; }
    if (!d["onlyIfUnsynced"].isNull() && !d["onlyIfUnsynced"].is<bool>()) {
      reply(400, "onlyIfUnsynced must be boolean"); return;
    }
    if ((d["onlyIfUnsynced"] | false) && clockReady()) { reply(200, "Time already synchronized"); return; }
    timeval tv = {time_t(epoch), 0}; settimeofday(&tv, nullptr);
    refreshRequested = true; lastWeatherAttempt = 0;
    reply(200, "Time set; environment refresh queued");
  });
  server.on("/api/test", HTTP_POST, [] {
    if (!authenticated(true)) return;
    if (!displayOn()) { reply(409, "Turn display on first"); return; }
    testUntil = millis() + 20000; reply(200, "Corner and mapping test: 20 seconds");
  });
  server.on("/api/art", HTTP_POST, [] {
    if (!authenticated(true)) return;
    reply(uploadOK ? 200 : 400, uploadOK ? "Bitmap saved" : uploadError);
  }, uploadArt);
  server.on("/api/storage/format", HTTP_POST, [] {
    if (!authenticated(true)) return;
    JsonDocument d; if (!bodyJson(d)) return;
    if (d["confirm"].as<String>() != "ERASE_ART") { reply(400, "Explicit art deletion confirmation required"); return; }
    if (uploadFile) uploadFile.close();
    uploadOK = false; artWidth = artHeight = 0;
    fsOK = artStorage().formatAndBegin();
    reply(fsOK ? 200 : 500, fsOK ? "Art storage initialized" : artStorage().error());
  });
  server.on("/api/art", HTTP_GET, [] {
    if (!authenticated()) return;
    if (!fsOK || !artStorage().exists("/art.bin")) { reply(404, "No bitmap"); return; }
    File f = artStorage().open("/art.bin", "r"); server.streamFile(f, "application/octet-stream");
  });
  server.on("/api/reboot", HTTP_POST, [] {
    if (!authenticated(true)) return; reply(200, "Restarting"); restartAt = millis() + 800;
  });
  server.onNotFound([] { if (authenticated()) reply(404, "Not found"); });
  server.begin();
}
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.setDebugOutput(true);
  bootStep("00 setup entered: PixelDesk ESP32-C3 GPIO5 diagnostic");
  esp_reset_reason_t resetReason = esp_reset_reason();
  Serial.printf("[BOOT] reset reason=%d (%s)\n", int(resetReason), resetReasonName(resetReason));
  bootStep("10 opening saved settings");
  bool prefsOK = prefs.begin("pixeldesk", false);
  Serial.printf("[BOOT] settings storage: %s\n", prefsOK ? "OK" : "FAILED");
  // Fixed AP / web login password for this ESP32-C3 port (no random password).
  constexpr char FIXED_PASSWORD[] = "12345678";
  devicePass = FIXED_PASSWORD;
  if (prefs.getString("admin", "") != String(devicePass)) prefs.putString("admin", devicePass);
  // Serial 'RESET' within the first 15 seconds clears only this application's settings.
  Serial.println("\nPixelDesk: type RESET + Enter within 15 seconds to reset settings.");
  bootStep("20 reading display configuration");
  JsonDocument d; String raw = prefs.getString("config", ""), error;
  if (raw.length() && !deserializeJson(d, raw)) { Config loaded; if (mergeConfig(d, loaded, error)) cfg = loaded; }
  bootStep("25 initializing brightness potentiometer GPIO3");
  // ESP32-C3 configures the ADC channel on first analogRead; set attenuation after
  // that. Skip the whole step when the knob is disabled (default on this port).
  if (cfg.knobEnabled) {
    pinMode(BRIGHTNESS_PIN, INPUT);
    analogReadResolution(12);
    analogRead(BRIGHTNESS_PIN);
    analogSetPinAttenuation(BRIGHTNESS_PIN, ADC_11db);
    brightnessTick(millis());
  }
  bootStep("30 mounting LittleFS");
  fsOK = artStorage().begin(); // Failure disables art storage; clock/web continue.
  Serial.printf("[BOOT] LittleFS: %s\n", fsOK ? "OK" : "FAILED");
  if (!fsOK) { Serial.print("[STORAGE] "); Serial.println(artStorage().error()); }
  bootStep("40 initializing WS2812 GPIO5");
  pixelStrip().begin(); initPanel(); loadArt();
  Serial.printf("[BOOT] panel buffer: %s\n", panelOK ? "OK" : "FAILED");
  bootStep("50 starting Wi-Fi");
  WiFi.persistent(false); WiFi.setHostname("pixeldesk"); WiFi.mode(WIFI_AP_STA); WiFi.setSleep(false);
  char suffix[7]; snprintf(suffix, sizeof(suffix), "%06lX", (unsigned long)(ESP.getEfuseMac() & 0xffffff));
  apName = "PixelDesk-" + String(suffix);
  bool apOK = WiFi.softAP(apName.c_str(), devicePass.c_str());
  Serial.printf("[BOOT] access point: %s\n", apOK ? "OK" : "FAILED");
  Serial.printf("AP: %s\nAP password / web password: %s\nWeb user: admin\n", apName.c_str(), devicePass.c_str());
  WiFi.setAutoReconnect(true);
  if (cfg.ssid.length()) WiFi.begin(cfg.ssid.c_str(), cfg.wifiPass.c_str());
  bootStep("60 starting network time");
  configureTime();
  bootStep("61 starting mDNS");
  if (MDNS.begin("pixeldesk")) MDNS.addService("http", "tcp", 80);
  bootStep("70 allocating weather task");
  weatherRequests = xQueueCreate(1, sizeof(WeatherRequest)); weatherResults = xQueueCreate(1, sizeof(WeatherResult));
  if (!weatherRequests || !weatherResults || xTaskCreate(weatherWorker, "weather", 12288, nullptr, 1, nullptr) != pdPASS) {
    if (weatherRequests) vQueueDelete(weatherRequests); if (weatherResults) vQueueDelete(weatherResults);
    weatherRequests = weatherResults = nullptr; strlcpy(weatherData.error, "Weather worker allocation failed", sizeof(weatherData.error));
  }
  bootStep("80 starting web server");
  setupRoutes();
  Serial.println("Open http://192.168.4.1 or http://pixeldesk.local");
  bootStep("90 setup complete");
}
void loop() {
  static bool firstLoop = true;
  if (firstLoop) bootStep("91 first display / web tick");
  uint32_t now = millis();
  server.handleClient(); brightnessTick(now); scheduleTick(); render(now);
  if (firstLoop) { firstLoop = false; bootStep("92 first tick completed"); }
  if (restartAt && int32_t(now - restartAt) >= 0) {
    Serial.println("[RESET] Restart requested by authenticated web API"); Serial.flush(); ESP.restart();
  }
  if (wifiChangeAt && int32_t(now - wifiChangeAt) >= 0) {
    wifiChangeAt = 0; WiFi.disconnect(false, false);
    if (cfg.ssid.length()) WiFi.begin(cfg.ssid.c_str(), cfg.wifiPass.c_str());
  }
  if (cfg.ssid.length() && WiFi.status() != WL_CONNECTED && now - lastReconnect > 30000) {
    lastReconnect = now; WiFi.reconnect();
  }
  static bool wasConnected = false;
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    Serial.printf("LAN address: http://%s\n", WiFi.localIP().toString().c_str());
    configureTime(); refreshRequested = true;
  }
  wasConnected = connected;
  // Do not consume a weather retry while the clock is still at the power-on epoch.
  // NTP runs in the background; retry setup if the first attempt did not complete.
  if (connected && !clockReady() && millis() - lastNtpAttempt >= 60000) configureTime();
  static bool clockWasReady = false;
  bool ready = clockReady();
  if (ready && !clockWasReady) {
    refreshRequested = true; lastWeatherAttempt = 0;
    Serial.println("[TIME] Clock ready; automatic environment refresh queued");
  }
  clockWasReady = ready;
  static int lastForecastPeriod = 0;
  tm calendar;
  if (localClock(calendar)) {
    int date = ForecastLogic::key({calendar.tm_year + 1900, calendar.tm_mon + 1, calendar.tm_mday});
    int period = date * 2 + int(ForecastLogic::tomorrow(calendar.tm_hour));
    if (lastForecastPeriod && period != lastForecastPeriod) {
      refreshRequested = true;
      if (displayedMode.startsWith("weather:")) pageStart = millis();
      Serial.println("[TIME] Forecast date / 22:00 period changed; refresh queued");
    }
    lastForecastPeriod = period;
  } else lastForecastPeriod = 0;
  if (weatherResults) {
    WeatherResult r;
    if (xQueueReceive(weatherResults, &r, 0) == pdTRUE) {
      weatherBusy = false;
      if (r.generation == weatherGeneration) {
        if (r.ok) {
          bool firstFreshWeather = !weatherData.ok || weatherStale();
          weatherData = r;
          // Give the selected environment item its full dwell after data recovers.
          if (firstFreshWeather && displayedMode.startsWith("weather:")) pageStart = millis();
        }
        else { strlcpy(weatherData.error, r.error, sizeof(weatherData.error)); Serial.println(r.error); }
        if (r.airRequested) {
          if (r.air.ok) airData = r.air;
          else {
            strlcpy(airData.error, r.air.error, sizeof(airData.error));
            Serial.println(r.air.error);
          }
        }
      } else lastWeatherAttempt = 0;
    }
  }
  bool environmentReady = weatherData.ok && !weatherData.error[0] && requiredForecastReady() &&
    (!cfg.airQuality || !airConfigured() || (airData.ok && !airData.error[0]));
  uint32_t interval = environmentReady ? WEATHER_INTERVAL : 60000;
  if (connected && !weatherBusy && (cfg.weather || cfg.mode == "weather" || manualRefreshRequested) &&
      ready && (refreshRequested || !lastWeatherAttempt || now - lastWeatherAttempt >= interval)) requestWeather();
  // Non-blocking serial recovery; never stops display/network while waiting for input.
  static String serialCommand;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      serialCommand.trim();
      if (now < 15000 && serialCommand == "RESET") {
        Serial.println("[RESET] Factory reset requested from serial"); Serial.flush();
        prefs.clear(); if (fsOK) artStorage().remove("/art.bin"); ESP.restart();
      }
      serialCommand = "";
    } else if (serialCommand.length() < 24) serialCommand += c;
  }
  delay(1);
}
