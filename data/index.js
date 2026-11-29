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
  document.getElementById("ledModeSelect").value = "LED_SOLID";
  fetch(`/set-LED-color?r=${r}&g=${g}&b=${b}`);
}

function sendBuzzerFreq(freq) {
  fetch(`/buzzer?freq-hz=${freq}`);
}

