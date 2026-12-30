#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <U8g2lib.h>
#include <WiFi.h>
#include <Wire.h>
#include <time.h>

#include <cctype>
#include <map>
#include <string>
#include <vector>

#include "pins.h"

#define VERSION "1.0.0"

// Full-buffer 128x64 I2C constructor
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

const int COLOR_SLEEP_MS = 10;

struct RGB {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

AsyncWebServer server(80);

enum LEDMode { LED_AUTO_CYCLE, LED_SOLID, LED_OFF };

volatile LEDMode ledMode = LED_AUTO_CYCLE;
RGB currentColor = {255, 0, 0};
RGB defaultSolidColor = {255, 0, 0};

int LEDCyclePhase = 0;
int LEDCycleStep = 0;
unsigned long lastLEDStepMs = 0;

volatile bool buzzerOn = true;
int defaultBuzzerFreq = 262;
int desiredBuzzerFreq = defaultBuzzerFreq;
int alertBuzzerFreq = 4000;
int currentBuzzerFreq = 0;

unsigned int ALERT_LENGTH_MS = 10000;
volatile bool inAlert = false;
unsigned long alertStartMsTimestamp = 0;

int lastButtonState = HIGH;
int debouncedButtonState = HIGH;
bool buttonWasPressed = false;
const unsigned long BUTTON_DEBOUNCE_MS = 50;
unsigned long lastButtonDebounceMs = 0;

const char* defaultMessage = "ESP32 Important Notifier v" VERSION;
const String defaultMessageString = String(defaultMessage);

String currentMessage = "";
bool messagePending = false;
String pendingMessage = "";

std::map<std::string, std::string> config;

int wifiDisconnectCode = 0;
const char* wifiDisconnectText = "";
int wifiDisconnectMs = 2147483647;

bool setupFailed = false;
std::string setupFailMessage = "";

void onWifiDisconnect(WiFiEvent_t event, WiFiEventInfo_t information) {
  const int tempWifiDisconnectCode =
      information.wifi_sta_disconnected.reason;  // Temporary because some shouldn't trigger it

  switch (tempWifiDisconnectCode) {
    case 201:
      wifiDisconnectText = "SSID not found";
      break;

    case 202:
    case 15:
    case 204:
      wifiDisconnectText = "Incorrect password";
      break;

    case 200:
      wifiDisconnectText = "Lost signal";
      break;

    case 210:
      wifiDisconnectText = "Security mismatch";
      break;

    case 203:
      wifiDisconnectText = "Association rejected";
      break;

    case 2:
      wifiDisconnectText = "Authentication timeout";
      break;

    case 1:
      wifiDisconnectText = "General connection failure (unspecified)";
      break;

    case 205:
      wifiDisconnectText = "General connection failure";
      break;

    case 5:
      wifiDisconnectText = "Router is full";
      break;

    case 14:
      wifiDisconnectText = "Encryption / integrity mismatch";
      break;

    case 3:
    case 8:
    case 12:
    case 36:
    case 206:
    case 207:
      // Not an error
      return;

    default:
      wifiDisconnectText = WiFi.disconnectReasonName((wifi_err_reason_t)tempWifiDisconnectCode);
      break;
  }

  wifiDisconnectMs = millis();
  wifiDisconnectCode = tempWifiDisconnectCode;
}

void onWifiReconnect(WiFiEvent_t, WiFiEventInfo_t) {
  wifiDisconnectCode = 0;
  wifiDisconnectText = 0;
  wifiDisconnectMs = 2147483647;
}

void setColor(RGB c) {
  analogWrite(RED_PIN, 255 - c.red);
  analogWrite(GREEN_PIN, 255 - c.green);
  analogWrite(BLUE_PIN, 255 - c.blue);
}

std::string getMissingConfigKeysMsg(const std::map<std::string, std::string>& config) {
  const char* required[] = {"ssid", "password", "tzInfo", "ntpServer"};
  const char* missing[4];
  size_t missingCount = 0;

  for (const char* key : required) {
    if (config.find(key) == config.end()) {
      missing[missingCount++] = key;
    }
  }

  std::string msg = "";

  if (missingCount > 0) {
    msg = std::string("Missing config key") + (missingCount == 1 ? "" : "s") + ": ";
    for (size_t i = 0; i < missingCount; i++) {
      msg += std::string(i ? ", " : "") + "'" + missing[i] + "'";
    }
  }

  return msg;
}

std::map<std::string, std::string> getConfigMap() {
  File file = LittleFS.open("/config.cfg", "r");
  if (!file || file.isDirectory()) {
    Serial.println(
        "Failed to open config.cfg in LittleFS, which contains WiFi and time syncronization "
        "information");
    return {};
  }

  String rawConfig = file.readString();
  file.close();
  std::string content(rawConfig.c_str());
  std::map<std::string, std::string> parseConfig;

  char* cLine = strtok(content.data(), "\n");
  while (cLine != nullptr) {
    std::string line(cLine);

    if (line.empty() || line == "\r" || !std::isalpha(static_cast<unsigned char>(line[0]))) {
      cLine = strtok(NULL, "\n");
      continue;
    }

    std::erase(line, '\r');

    size_t sep = line.find('=');
    if (sep == std::string::npos) {
      Serial.println("A line in the configuration file does not include the '=' seperator");
      cLine = strtok(NULL, "\n");
      continue;
    };

    parseConfig.insert({line.substr(0, sep), line.substr(sep + 1)});

    cLine = strtok(NULL, "\n");
  }

  const std::string missingKeysMsg = getMissingConfigKeysMsg(parseConfig);
  if (!missingKeysMsg.empty()) {
    Serial.println(missingKeysMsg.c_str());
  }

  return parseConfig;
}

void setup() {
  Serial.begin(115200);
  delay(100);

  Serial.println("ESP32 Important Notifier v" VERSION);

  // The red, green, and blue pins all correspond to one RGB LED
  // Because it is Common Anode RGB LED, HIGH equals 0V, not LOW
  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);
  digitalWrite(RED_PIN, HIGH);
  digitalWrite(GREEN_PIN, HIGH);
  digitalWrite(BLUE_PIN, HIGH);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(PASSIVE_BUZZER_PIN, OUTPUT);
  digitalWrite(PASSIVE_BUZZER_PIN, LOW);

  if (!LittleFS.begin(true)) {
    setupFailed = true;
    setupFailMessage = "LittleFS mount failed";
    return;
  }
  Serial.println("LittleFS Mounted");
  const bool indexExists = LittleFS.exists("/index.html");
  Serial.println(indexExists ? "/index.html found" : "/index.html missing");
  if (!indexExists) {
    setupFailed = true;
    setupFailMessage = "index.html in LittleFS does not exist";
    return;
  }

  config = getConfigMap();
  const std::string missingKeysMsg = getMissingConfigKeysMsg(config);
  if (!missingKeysMsg.empty()) {
    setupFailed = true;
    setupFailMessage = missingKeysMsg;
    return;
  }
  delay(100);

  WiFi.onEvent(onWifiDisconnect, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent(onWifiReconnect, ARDUINO_EVENT_WIFI_STA_CONNECTED);
  WiFi.mode(WIFI_STA);
  WiFi.begin(config["ssid"].c_str(), config["password"].c_str());
  WiFi.setSleep(false);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.println("Connecting to WiFi...");

    if (wifiDisconnectCode && ((millis() - wifiDisconnectMs) > 2000)) {
      WiFi.disconnect(true);
      setupFailed = true;
      setupFailMessage =
          "WiFi disconnect code " + std::to_string(wifiDisconnectCode) + ": " + wifiDisconnectText;
      return;
    }
  }

  Serial.println(WiFi.localIP());

  configTzTime(config["tzInfo"].c_str(), config["ntpServer"].c_str());

  struct tm timeinfo;
  while (!getLocalTime(&timeinfo)) {
    Serial.println("Waiting for NTP time syncronization to complete");
    delay(500);
  }
  delay(100);

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);  // SDA = 33, SCL = 32
  Wire.setClock(100000);
  u8g2.begin();
  u8g2.setContrast(180);
  u8g2.setFontPosTop();
  putText(defaultMessage);
  delay(50);

  if (config.empty()) {
    setupFailed = true;
    setupFailMessage = "Missing config.cfg in LittleFS";
    return;
  }

  setColor(currentColor);
  delay(50);

  tone(PASSIVE_BUZZER_PIN, desiredBuzzerFreq);
  currentBuzzerFreq = desiredBuzzerFreq;

  server.on("/buzzer", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (!request->hasParam("on") && !request->hasParam("freq-hz")) {
      request->send(400, "text/plain",
                    "Must include 'on', 'freq-hz', or both parameters to /buzzer call.");
      return;
    }

    if (request->hasParam("freq-hz")) {
      String freqStr = request->getParam("freq-hz")->value();
      int f = freqStr.toInt();

      if (String(f) != freqStr || f < 0 || f > 5000) {
        request->send(
            400, "text/plain",
            "freq-hz parameter must be a numeral between 0 and 5000 without a leading zero.");
        return;
      }

      desiredBuzzerFreq = f;
      defaultBuzzerFreq = f;
    }

    if (request->hasParam("on")) {
      String val = request->getParam("on")->value();
      buzzerOn = (val == "1" || val == "true" || val == "on");

      if (buzzerOn) {
        tone(PASSIVE_BUZZER_PIN, desiredBuzzerFreq);
        currentBuzzerFreq = desiredBuzzerFreq;
      } else {
        noTone(PASSIVE_BUZZER_PIN);
        currentBuzzerFreq = 0;
      }
    }

    request->send(200, "text/plain", "Success");
  });

  server.on("/led", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (!request->hasParam("mode") && !request->hasParam("color")) {
      request->send(400, "text/plain",
                    "At least one of the following parameters are required: 'mode', and 'color.' "
                    "Neither have been recieved.");
      return;
    }

    if (request->hasParam("color")) {
      String hexStr = request->getParam("color")->value();
      if (hexStr.startsWith("#")) {
        hexStr.remove(0, 1);
      }

      if (hexStr.length() != 6) {
        request->send(400, "text/plain",
                      "Invalid value for 'color' parameter: must be a 6-character hex code");
        return;
      }

      const char* str = hexStr.c_str();
      char* endptr = nullptr;

      long number = strtol(str, &endptr, 16);

      if (*endptr != '\0' || endptr != str + 6 || str[0] == '-' || str[0] == '+') {
        request->send(400, "text/plain",
                      "Invalid value for 'color' parameter: must not contain non-hex characters");
        return;
      }

      RGB c = {(uint8_t)((number >> 16) & 0xFF), (uint8_t)((number >> 8) & 0xFF),
               (uint8_t)(number & 0xFF)};

      currentColor = c;
      defaultSolidColor = c;

      ledMode = LED_SOLID;
    }

    if (request->hasParam("mode")) {
      String val = request->getParam("mode")->value();

      if (val == "LED_AUTO_CYCLE") {
        ledMode = LED_AUTO_CYCLE;
      } else if (val == "LED_SOLID") {
        ledMode = LED_SOLID;
      } else if (val == "LED_OFF") {
        ledMode = LED_OFF;
      } else {
        request->send(400, "text/plain",
                      "Invalid value for parameter mode: " + val +
                          ". Supported values are: LED_AUTO_CYCLE, LED_SOLID, and LED_OFF.");
        return;
      }
    }

    request->send(200, "text/plain", "Success");
  });

  server.on("/alert", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (!request->hasParam("msg") && !request->hasParam("clear")) {
      request->send(400, "text/plain",
                    "Missing required parameter. Required parameters include: msg, and clear.");
      return;
    }

    if (request->hasParam("msg")) {
      String msg = request->getParam("msg")->value();

      inAlert = true;
      alertStartMsTimestamp = millis();

      messagePending = true;
      pendingMessage = msg;
    }

    if (request->hasParam("clear")) {
      inAlert = false;
      desiredBuzzerFreq = defaultBuzzerFreq;
      currentBuzzerFreq = desiredBuzzerFreq;
      tone(PASSIVE_BUZZER_PIN, currentBuzzerFreq);

      messagePending = true;
      pendingMessage = defaultMessage;
    }

    request->send(200, "text/plain", "Success");
  });

  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  server.onNotFound([](AsyncWebServerRequest* request) {
    request->send(404, "text/plain", "The page you requested has not been found.");
  });

  server.begin();
}

const char* getFormattedTime() {
  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) {
    return "Error: Time not syncronized";
  }

  static char timeString[12];
  strftime(timeString, sizeof(timeString), "%I:%M %p", &timeinfo);

  return timeString;
}

void updateClock() {
  if (inAlert || messagePending) return;

  const char* currentTime = getFormattedTime();

  char clockStr[64];
  snprintf(clockStr, sizeof(clockStr), "%s\n%s", defaultMessage, currentTime);

  if (String(clockStr) == currentMessage) return;

  if (String(currentTime).startsWith("Error")) {
    putText(defaultMessage);
    return;
  }

  putText(clockStr);
  return;
}

void updateScreenMessage() {
  if (!messagePending) return;

  putText(pendingMessage.c_str());
  messagePending = false;
  currentMessage = pendingMessage;
}

void handleAlertTiming() {
  if (!inAlert) return;

  unsigned long now = millis();
  if (now - alertStartMsTimestamp >= ALERT_LENGTH_MS) {
    inAlert = false;
    desiredBuzzerFreq = defaultBuzzerFreq;
    currentBuzzerFreq = desiredBuzzerFreq;
    tone(PASSIVE_BUZZER_PIN, currentBuzzerFreq);
    putText(defaultMessage);
  }
}

void updateLEDColors() {
  if (inAlert) {
    currentColor = {255, 0, 0};
    setColor(currentColor);
    return;
  }

  if (ledMode == LED_OFF) {
    currentColor = {0, 0, 0};
  } else if (ledMode == LED_SOLID) {
    currentColor = defaultSolidColor;
  } else {
    // LED_AUTO_CYCLE enum
    unsigned long now = millis();
    if (now - lastLEDStepMs < COLOR_SLEEP_MS) return;
    lastLEDStepMs = now;

    if (LEDCyclePhase == 0) {
      currentColor = {(uint8_t)(255 - LEDCycleStep), (uint8_t)(LEDCycleStep), 0};
    } else if (LEDCyclePhase == 1) {
      currentColor = {0, (uint8_t)(255 - LEDCycleStep), (uint8_t)(LEDCycleStep)};
    } else {
      currentColor = {(uint8_t)(LEDCycleStep), 0, (uint8_t)(255 - LEDCycleStep)};
    }

    ++LEDCycleStep;
    if (LEDCycleStep > 255) {
      LEDCycleStep = 0;
      LEDCyclePhase = (LEDCyclePhase + 1) % 3;
    }
  }

  setColor(currentColor);
}

void updateBuzzerTone() {
  if (inAlert) {
    if (currentBuzzerFreq == alertBuzzerFreq) return;

    tone(PASSIVE_BUZZER_PIN, alertBuzzerFreq);
    currentBuzzerFreq = alertBuzzerFreq;
    return;
  }

  if (!buzzerOn) {
    noTone(PASSIVE_BUZZER_PIN);
    currentBuzzerFreq = 0;
    return;
  }

  if (desiredBuzzerFreq == currentBuzzerFreq) return;

  tone(PASSIVE_BUZZER_PIN, desiredBuzzerFreq);
  currentBuzzerFreq = desiredBuzzerFreq;
}

void handleInputButton() {
  int currentState = digitalRead(BUTTON_PIN);

  if (millis() < 5000) {
    lastButtonState = currentState;
    debouncedButtonState = currentState;
    lastButtonDebounceMs = millis();
    return;
  }

  if (currentState != lastButtonState) lastButtonDebounceMs = millis();

  if ((millis() - lastButtonDebounceMs) >= BUTTON_DEBOUNCE_MS) {
    if (currentState != debouncedButtonState) {
      debouncedButtonState = currentState;

      if (debouncedButtonState == LOW) {
        Serial.println("Debounced button state has switched to LOW.");
        buttonWasPressed = true;
      } else if (debouncedButtonState == HIGH && buttonWasPressed) {
        if (inAlert) {
          Serial.println(
              "Debounced button state has switched to HIGH, and the button was pressed.");
          buttonWasPressed = false;
          inAlert = false;
          desiredBuzzerFreq = defaultBuzzerFreq;
          currentBuzzerFreq = desiredBuzzerFreq;
          tone(PASSIVE_BUZZER_PIN, currentBuzzerFreq);
          putText(defaultMessage);
        }
      }
    }

    lastButtonState = currentState;
  }
}

void putText(const char* text) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_helvB10_tr);

  int x = 0;
  int y = 0;
  int lineH = u8g2.getMaxCharHeight() + 2;
  int maxW = u8g2.getDisplayWidth();
  int maxH = u8g2.getDisplayHeight();
  char ch[2] = {0, 0};

  for (int i = 0; text[i] != '\0'; ++i) {
    if (text[i] == '\n') {
      x = 0;
      y += lineH;
      if (y + lineH > maxH) break;
      continue;
    }

    ch[0] = text[i];
    int w = u8g2.getUTF8Width(ch);

    if (x + w > maxW) {
      x = 0;
      y += lineH;
      if (y + lineH > maxH) break;
    }

    u8g2.drawUTF8(x, y, ch);
    x += w;
  }

  currentMessage = text;

  u8g2.sendBuffer();
}

void loop() {
  if (setupFailed) {
    Serial.print("[SETUP FAIL] ");
    Serial.println((!setupFailMessage.empty() ? setupFailMessage : "Message missing").c_str());
    Serial.print(
        "Because of the setup fail, an infinite loop will begin to halt the execution of this "
        "firmware. The message provided was: ");
    Serial.println((!setupFailMessage.empty() ? setupFailMessage : "(not provided)").c_str());

    Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);  // SDA = 33, SCL = 32
    Wire.setClock(100000);
    u8g2.begin();
    u8g2.setContrast(180);
    u8g2.setFontPosTop();

    setColor(currentColor);  // Red

    putText(setupFailMessage.c_str());

    tone(PASSIVE_BUZZER_PIN, desiredBuzzerFreq);
    currentBuzzerFreq = desiredBuzzerFreq;

    while (true) {
      delay(1000);
    }
  }

  handleAlertTiming();
  handleInputButton();
  updateClock();
  updateScreenMessage();
  updateLEDColors();
  updateBuzzerTone();
}