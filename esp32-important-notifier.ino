#include <WiFi.h>
#include <Wire.h>
#include <ESPAsyncWebServer.h>
#include <U8g2lib.h>
#include "pins.h"

// Full-buffer 128x64 I2C constructor
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

const int COLOR_SLEEP_MS = 10;

struct RGB {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

#include "secrets.inc"

AsyncWebServer server(80);

enum LEDMode {
  LED_AUTO_CYCLE,
  LED_SOLID,
  LED_OFF
};

volatile LEDMode ledMode = LED_AUTO_CYCLE;
RGB currentColor = { 255, 0, 0 };
RGB defaultSolidColor = { 255, 0, 0 };

int LEDCyclePhase = 0;
int LEDCycleStep = 0;
unsigned long lastLEDStepMs = 0;

volatile bool buzzerOn = true;
int defaultBuzzerFreq = 262;
int desiredBuzzerFreq = defaultBuzzerFreq;
int alertBuzzerFreq = 4000;
int currentBuzzerFreq = 0;

unsigned int ALERT_LENGTH_MS = 10000;
bool inAlert = false;
unsigned long alertStartMsTimestamp = 0;

const char* defaultMessage = "ESP32 Important Notifier";

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
  <body>
    <h2>ESP32 Important Notifier</h2>
    <label>
      LED Mode:
      <select id="ledModeSelect" onchange="sendLEDMode(this.value)">
        <option value="LED_AUTO_CYCLE">Automatic Cycle</option>
        <option value="LED_SOLID">Solid Color</option>
        <option value="LED_OFF">Off</option>
      </select>
    </label>
    <label>
      LED Color (if applicable):
      <input type="color" id="rgbPicker" value="#ff0000" onchange="sendColor(this.value)">
    </label>
    <label>
      <input type="text" id="customAlertTextInput" maxlength="47" placeholder="Enter alert text">
      <button onclick="sendAlert()">Send Alert</button>
      <button onclick="fetch(`/alert?clear`)">Clear Alert</button>
    </label>
    <label>
      Buzzer
      <input type="number" id="buzzerFreqInput" min="0" max="5000" onchange="sendBuzzerFreq(this.value)" placeholder="Freq">
      <button onclick="fetch('/buzzer?on=0')">Mute</button>
      <button onclick="fetch('/buzzer?on=1')">Unmute</button>
    </label>

    <script>
      function sendLEDMode(mode) {
        fetch(`/set-LED-mode?mode=${mode}`);
      }

      function sendAlert() {
        const raw = document.getElementById("customAlertTextInput").value;
        const encoded = encodeURIComponent(raw);
        fetch(`/alert?msg=${encoded}`);
      }

      function sendColor(hex) {
        const r = parseInt(hex.slice(1, 3), 16);
        const g = parseInt(hex.slice(3, 5), 16);
        const b = parseInt(hex.slice(5, 7), 16);
        document.getElementById('ledModeSelect').value = 'LED_SOLID';
        fetch(`/set-LED-color?r=${r}&g=${g}&b=${b}`);
      }

      function sendBuzzerFreq(freq) {
        fetch(`/buzzer?freq-hz=${freq}`);
      }
    </script>
  </body>
</html>
)rawliteral";

void setColor(RGB c) {
  analogWrite(RED_PIN, 255 - c.red);
  analogWrite(GREEN_PIN, 255 - c.green);
  analogWrite(BLUE_PIN, 255 - c.blue);
}

void setup() {
  Serial.begin(115200);

  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);
  pinMode(PASSIVE_BUZZER_PIN, OUTPUT);

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);  // SDA = 33, SCL = 32
  Wire.setClock(100000);
  u8g2.begin();
  u8g2.setContrast(255);
  u8g2.setFontPosTop();

  putText(defaultMessage);

  tone(PASSIVE_BUZZER_PIN, desiredBuzzerFreq);
  currentBuzzerFreq = desiredBuzzerFreq;

  setColor(currentColor);

  WiFi.begin(ssid, password);
  WiFi.setSleep(false);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }

  Serial.println(WiFi.localIP());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", INDEX_HTML);
  });

  server.on("/buzzer", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("on") && !request->hasParam("freq-hz")) {
      request->send(400, "text/plain", "Must include 'on', 'freq-hz', or both parameters to /buzzer call.");
      return;
    }

    if (request->hasParam("on")) {
      String val = request->getParam("on")->value();
      buzzerOn = (val == "1" || val == "true" || val == "on");

      if (buzzerOn) {
        tone(PASSIVE_BUZZER_PIN, desiredBuzzerFreq);
        currentBuzzerFreq = desiredBuzzerFreq;
      } else {
        noTone(PASSIVE_BUZZER_PIN);
      }
    }

    if (request->hasParam("freq-hz")) {
      int f = request->getParam("freq-hz")->value().toInt();
      if (f >= 0 && f <= 5000) {
        desiredBuzzerFreq = f;
        defaultBuzzerFreq = f;
      } else {
        request->send(400, "text/plain", "freq-hz parameter must be between 0 and 5000.");
        return;
      }
    }

    request->send(200, "text/plain", "Success");
  });

  server.on("/set-LED-mode", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("mode")) {
      request->send(400, "text/plain", "Missing required parameters. Required parameters are: mode.");
      return;
    }

    String val = request->getParam("mode")->value();

    if (val == "LED_AUTO_CYCLE") {
      ledMode = LED_AUTO_CYCLE;
    } else if (val == "LED_SOLID") {
      ledMode = LED_SOLID;
    } else if (val == "LED_OFF") {
      ledMode = LED_OFF;
    } else {
      request->send(400, "text/plain", "Invalid value for parameter mode: " + val + ". Supported values are: LED_AUTO_CYCLE, LED_SOLID, and LED_OFF.");
      return;
    }

    request->send(200, "text/plain", "Success");
  });

  server.on("/set-LED-color", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("r") || !request->hasParam("g") || !request->hasParam("b")) {
      request->send(400, "text/plain", "Missing required parameters. Required parameters are: r, g, b (all 0 - 255).");
      return;
    }
    RGB c = {
      (uint8_t)constrain(request->getParam("r")->value().toInt(), 0, 255),
      (uint8_t)constrain(request->getParam("g")->value().toInt(), 0, 255),
      (uint8_t)constrain(request->getParam("b")->value().toInt(), 0, 255)
    };

    currentColor = c;
    defaultSolidColor = c;

    ledMode = LED_SOLID;

    request->send(200, "text/plain", "Success");
  });

  server.on("/alert", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("msg") && !request->hasParam("clear")) {
      request->send(400, "text/plain", "Missing required parameter. Required parameters include: msg, and clear.");
      return;
    }

    if (request->hasParam("msg")) {
      String msg = request->getParam("msg")->value();
      putText(msg.c_str());

      inAlert = true;
      alertStartMsTimestamp = millis();
    }

    if (request->hasParam("clear")) {
      inAlert = false;
      desiredBuzzerFreq = defaultBuzzerFreq;
      putText(defaultMessage);
    }

    request->send(200, "text/plain", "Success");
  });

  server.begin();
}

void handleAlertTiming() {
  if (!inAlert) return;

  unsigned long now = millis();
  if (now - alertStartMsTimestamp >= ALERT_LENGTH_MS) {
    inAlert = false;
    desiredBuzzerFreq = defaultBuzzerFreq;
  }

  return;
}

void updateLEDColors() {
  if (inAlert) {
    currentColor = { 255, 0, 0 };
    setColor(currentColor);
    return;
  }


  if (ledMode == LED_OFF) {
    currentColor = { 0, 0, 0 };
  } else if (ledMode == LED_SOLID) {
    currentColor = defaultSolidColor;
  } else {
    // LED_AUTO_CYCLE enum
    unsigned long now = millis();
    if (now - lastLEDStepMs < COLOR_SLEEP_MS) return;
    lastLEDStepMs = now;

    if (LEDCyclePhase == 0) {
      currentColor = { (uint8_t)(255 - LEDCycleStep), (uint8_t)(LEDCycleStep), 0 };
    } else if (LEDCyclePhase == 1) {
      currentColor = { 0, (uint8_t)(255 - LEDCycleStep), (uint8_t)(LEDCycleStep) };
    } else {
      currentColor = { (uint8_t)(LEDCycleStep), 0, (uint8_t)(255 - LEDCycleStep) };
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
    tone(PASSIVE_BUZZER_PIN, alertBuzzerFreq);
    currentBuzzerFreq = alertBuzzerFreq;
    return;
  }


  if (!buzzerOn) {
    noTone(PASSIVE_BUZZER_PIN);
    return;
  }

  if (desiredBuzzerFreq == currentBuzzerFreq) return;

  tone(PASSIVE_BUZZER_PIN, desiredBuzzerFreq);
  currentBuzzerFreq = desiredBuzzerFreq;
}

void putText(const char *text) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_helvB12_tr);

  int x = 0;
  int y = 0;
  int lineH = u8g2.getMaxCharHeight() + 2;
  int maxW = u8g2.getDisplayWidth();
  int maxH = u8g2.getDisplayHeight();
  char ch[2] = { 0, 0 };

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

  u8g2.sendBuffer();
}

void loop() {
  handleAlertTiming();
  updateLEDColors();
  updateBuzzerTone();
}