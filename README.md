# ESP32 Important Notifier

The ESP32 Important Notifier is a device that sits on your desk that can have its colors, sounds, and text for alerts controlled by a webserver it is running. 

ESP32 Carrier Board Schematic:
![Schematic](docs/schematic.svg)

## How To Set Up

1. Assemble the device using [this schematic](docs/schematic.svg). It should use an ESP32 Dev Module, specifically with 30 pins. The tested example is on the ESP32-D0WD-V3 Carrier Board.
2. Create a file at `/firmware/config.inc`, and insert this template into it:
```cpp
// The WiFi Network must not be only 5GHz. It must support 2.4GHz.
// If there is an issue with the WiFi, you won't know
const char* ssid = "Your WIFI Name";
const char* password = "Your WIFI Password";

// These help the device syncronize the time to display a clock when it is idle
// You can leave these defaults, or change them to conform with your locale better
// This default is for the US Eastern Timezone, which works for most of the US and some of Canada
const char* tzInfo = "EST5EDT,M3.2.0,M11.1.0";
const char* ntpServer = "pool.ntp.org";
```
3. Flash the firmware onto the device using the Arduino IDE. The sketch is at `/firmware`.
4. Flash the LittleFS onto the device. The data is located at `/firmware/data`. It stores the code for the web server.
5. It is now all complete!

## Getting to the Website

1, Ensure that your device and the ESP32 Important Notifier are on the same WiFi network
2. Connect the ESP32 Important Notifier to your computer, and monitor the serial console as it turns on
3. Put the IP address you find in the serial console into your browser, and make sure you include `http://` (and not `https://`)

## Common Errors

### WiFi Issue

1. Ensure that the WiFi network supports 2.4GHz connections
2. Ensure that the SSID provided at `/firmware/config.inc` perfectly matches your WiFi name
3. Ensure that the password provided at `/firmware/config.inc` perfectly matches your WiFi password
4. Ensure that the device is not out of range of the WiFi network
5. Ensure that the device is not being blocked by your router's configuration or rules

### Screen Looks Weird or Blank

1. Ensure that the screen uses the SSD1306 driver
2. Ensure that the screen is not damaged
3. Ensure that the screen's connections are firm and are not severed
4. Ensure that the screen is receiving between 3.3V and 5V DC
5. Ensure that the screen's power source has at least 30mA of spare current capacity
6. Ensure that the screen is receiving clean power
7. Ensure that the screen is connected to the right pins on the device: VDD to 3V3, SCL to D32, SDA to D33, GND to GND

### Alert Clear Button does Not Work

1. Ensure that the button is firmly connected to the breadboard or PCB
2. Ensure that the button is connected to GND on one side and pin D14 on the other
3. Ensure that you are holding the button for at least a fraction of a second before being released

### The Clock is Wrong or Missing

1. Ensure that the device has been able to establish a WiFi connection
2. Ensure that the NTP server provided at `/firmware/config.inc` is reachable
3. Ensure that the timezone information provided at `/firmware/config.inc` is a valid POSIX timezone string

### The LED is Not Working

1. Ensure that it a Common Anode LED, and not a Common Cathode LED
2. Ensure that the long leg is connected to 3V3
3. Ensure that the red, green, and blue legs are connected to D25, D26, and D27 pins repsectively
4. Ensure that every color leg has a 100 Ohm resistor in between it and the device's pin


## Contributing

Contributions are what make open-source projects important. All contributions are highly appreciated.

* **Found a bug or issue**: Open an Issue and thoroughly explain the problem and the steps to reproduce it.
* **Have an idea**: Open an Issue and explain your idea as much as possible and why you think it would be a good addition to Corpustein.

## Security

For information on reporting security vulnerabilities in Corpustein, see [SECURITY.md](SECURITY.md)

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for more information.
