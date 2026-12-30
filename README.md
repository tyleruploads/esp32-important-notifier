# ESP32 Important Notifier

The ESP32 Important Notifier is a device that sits on your desk that can have its colors, sounds, and text for alerts controlled by a webserver it is running. 

ESP32 Carrier Board Schematic:
![Schematic](docs/schematic.svg)

## Setup

**Prerequisites:**
* [esptool](https://github.com/espressif/esptool) and [mklittlefs](https://github.com/earlephilhower/mklittlefs) installed
* Your local POSIX timezone string (you can get it [here](https://www.circuits-diy.com/tools/posix-time-zone-string-generator))

1. Clone the repository onto your computer
2. Assemble the device using [this schematic](docs/schematic.svg). It should use an ESP32 Dev Module, specifically with 30 pins. The tested example is on the ESP32-D0WD-V3 Carrier Board.
3. Connect the device to your computer using a Micro USB cable that carries data, and make sure you have serial port permissions
4. Make a new file at `/firmware/data/config.cfg`, and insert this template into it:
```ini
// The WiFi Network must not be only 5GHz. It must support 2.4GHz.
ssid=WiFi Name
password=WiFi Password

// These help the device synchronize the time to display a clock when it is idle
// You can leave these defaults, or change them to conform with your locale better
// tzInfo defaults to American New York Time (replace with your local POSIX timezone string)
tzInfo=EST5EDT,M3.2.0,M11.1.0
ntpServer=pool.ntp.org
```
5. Build the packaged LittleFS with this command:
```bash
mklittlefs -c ./firmware/data -b 4096 -p 256 -s 0x160000 littlefs.bin
```
6. Flash the newest [esp32-important-notifier firmware](https://github.com/tyleruploads/esp32-important-notifier/releases/latest/download/firmware.ino.merged.bin) and the packaged LittleFS onto the device with [esptool](https://github.com/espressif/esptool) at offsets 0x0 and 0x290000, using this command:
```bash
esptool --chip esp32 --port <PORT> --baud 921600 write-flash 0x0 firmware.ino.merged.bin
esptool --chip esp32 --port <PORT> --baud 921600 write-flash 0x290000 littlefs.bin
```

## Getting to the Website

1. Ensure that your device and the ESP32 Important Notifier are on the same WiFi network
2. Connect the ESP32 Important Notifier to your computer, and monitor the serial console as it turns on
3. Put the IP address you find in the serial console into your browser, and make sure you include `http://` (and not `https://`)

## Common Errors

### WiFi Issue

1. Ensure that the WiFi network supports 2.4GHz connections
2. Ensure that the SSID provided at `/firmware/data/config.cfg` perfectly matches your WiFi name
3. Ensure that the password provided at `/firmware/data/config.cfg` perfectly matches your WiFi password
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
2. Ensure that the NTP server provided at `/firmware/data/config.cfg` is reachable
3. Ensure that the timezone information provided at `/firmware/data/config.cfg` is a valid POSIX timezone string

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
