function sendLEDMode(mode) {
  fetch(`/led?mode=${mode}`);
}

function sendAlert() {
  const raw = document.getElementById("customAlertTextInput").value;
  const encoded = encodeURIComponent(raw);
  fetch(`/alert?msg=${encoded}`);
}

function sendColor(hex) {
  document.getElementById("ledModeSelect").value = "LED_SOLID";
  fetch(`/led?color=${hex.slice(1)}`);
}

function sendBuzzerFreq(freq) {
  fetch(`/buzzer?freq-hz=${freq}`);
}

