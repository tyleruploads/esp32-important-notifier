#pragma once

// Hardware Pin Assignments (ESP32-D0WD-V3 Dev Kit)

// 4-Pin Through-Hole Common Anode RGB LED
constexpr int RED_PIN = 25;
constexpr int GREEN_PIN = 26;
constexpr int BLUE_PIN = 27;

// Passive Buzzer
constexpr int PASSIVE_BUZZER_PIN = 13;

// User-Input Button
constexpr int BUTTON_PIN = 14;

// Golden Morning GME12864-11-12-13 0.96 Inch Monochrome Display Module
constexpr int PIN_OLED_SCL = 32;  // I2C Serial Clock Port
constexpr int PIN_OLED_SDA = 33;  // I2C Serial Data Port