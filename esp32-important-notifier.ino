#include <WiFi.h>
#include <ESPAsyncWebServer.h>

const int RED_PIN = 25;
const int GREEN_PIN = 26;
const int BLUE_PIN = 27;

const int PASSIVE_BUZZER_PIN = 13;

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

int LEDCyclePhase = 0;
int LEDCycleStep = 0;
unsigned long lastLEDStepMs = 0;

volatile bool buzzerOn = true;
int buzzerFreq = 262;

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
    <button onclick="fetch('/buzzer?on=0')">Mute Buzzer</button>
    <button onclick="fetch('/buzzer?on=1')">Unmute Buzzer</button>

    <script>
      function sendLEDMode(mode) {
        fetch(`/set-LED-mode?mode=${mode}`);
      }

      function sendColor(hex) {
        const r = parseInt(hex.slice(1, 3), 16);
        const g = parseInt(hex.slice(3, 5), 16);
        const b = parseInt(hex.slice(5, 7), 16);
        document.getElementById('ledModeSelect').value = 'LED_SOLID';
        fetch(`/set-LED-color?r=${r}&g=${g}&b=${b}`);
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

  tone(PASSIVE_BUZZER_PIN, buzzerFreq);
  setColor(currentColor);

  WiFi.begin(ssid, password);
  WiFi.setSleep(false);
  while (WiFi.status() != WL_CONNECTED) {
    delay (1000);
    Serial.println("Connecting to WiFi...");
  }

  Serial.println(WiFi.localIP());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", INDEX_HTML);
  });

  server.on("/buzzer", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("on")) {
      request->send(400, "text/plain", "Missing required parameters. Required parameters are: on (true or false).");
      return;
    }

    String val = request->getParam("on")->value();
    buzzerOn = (val == "1" || val == "true" || val == "on");

    if (buzzerOn) {
      tone(PASSIVE_BUZZER_PIN, buzzerFreq);
    } else {
      noTone(PASSIVE_BUZZER_PIN);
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
  currentColor = {
    (uint8_t)constrain(request->getParam("r")->value().toInt(), 0, 255),
    (uint8_t)constrain(request->getParam("g")->value().toInt(), 0, 255),
    (uint8_t)constrain(request->getParam("b")->value().toInt(), 0, 255)
  };

  ledMode = LED_SOLID;

  request->send(200, "text/plain", "Success");
});

  server.begin();
}

void updateLEDColors() {
  if (ledMode == LED_OFF) {
    currentColor = {0, 0, 0};
  } else if (ledMode == LED_SOLID) {
    // Keep current color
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
  if (!buzzerOn) {
    noTone(PASSIVE_BUZZER_PIN);
    return;
  }
  tone(PASSIVE_BUZZER_PIN, buzzerFreq);
}

void loop() {
  updateLEDColors();
  updateBuzzerTone();
}