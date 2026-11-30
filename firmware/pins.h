#pragma once

/*
  Hardware Pin Assignments (ESP32-D0WD-V3 Breadboard)
  Only uses left side, with the only exception being the 3.3V pin on right side

  Golden Morning GME12864-49 0.96 Inch White Screen Connections:
    GND -> GND
    VDD -> 3.3V (shared with common anode of RGB LED)
    SCK -> D32, Pin 32 (referenced as SCL in code)
    SDA -> D33, Pin 33
*/

// 4-Pin Through-Hole Common Anode RGB LED
constexpr int RED_PIN = 25;
constexpr int GREEN_PIN = 26;
constexpr int BLUE_PIN = 27;

// Passive Buzzer
constexpr int PASSIVE_BUZZER_PIN = 13;

// User-Input Button
constexpr int BUTTON_PIN = 14;

// Golden Morning GME12864-49 0.96 Inch White Screen
constexpr int PIN_OLED_SCL = 32;  // Labeled SCK on Module, I2C Serial Clock Port
constexpr int PIN_OLED_SDA = 33;  // I2C Serial Data Port