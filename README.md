# Management-System
ESP32-based Management System with TFT menu navigation, RFID card identification, SD card logging, and planned role-based access for School, Food Shop, Bazaar, and Hospital modules.
# ESP32 Management System

An ESP32-based multi-module Management System built using an ST7789 TFT display, RC522 RFID reader, SD card storage, and physical navigation buttons.

The project is designed to provide a simple interface for managing different services through a single embedded system.

## Features

### Currently Working
- ST7789 TFT display interface
- Home menu with School, Food Shop, Bazaar, and Hospital
- Up, Down, Left, Right, and Select button navigation
- RC522 RFID card scanning
- RFID UID display on the TFT and Serial Monitor
- SD card initialization and RFID scan logging
- Shared SPI communication between peripherals

### Planned Features
- RFID-based login system
- User database stored on the SD card
- User information managed through Excel and CSV
- Separate menus for Admin, Teacher, and Student
- Admin-controlled teacher approval
- Role-based access to system modules
- School management functionality
- Food Shop, Bazaar, and Hospital modules

## Hardware

| Component | Description |
|---|---|
| ESP32 | Main controller |
| ST7789 TFT | Display and menu interface |
| RC522 | RFID card reader |
| MicroSD card module | User database and data storage |
| Push buttons | Menu navigation |

## Pin Configuration

### TFT Display

| Signal | ESP32 GPIO |
|---|---:|
| CS | 5 |
| DC | 2 |
| RST | 4 |
| SCK | 18 |
| MOSI | 23 |

### RC522 RFID Reader

| Signal | ESP32 GPIO |
|---|---:|
| SDA / SS | 21 |
| RST | 22 |
| SCK | 18 |
| MISO | 19 |
| MOSI | 23 |

### SD Card

| Signal | ESP32 GPIO |
|---|---:|
| CS | 16 |
| SCK | 18 |
| MISO | 19 |
| MOSI | 23 |

The TFT, RC522, and SD card share the SPI bus. Each device uses its own chip-select pin.

### Navigation Buttons

| Button | ESP32 GPIO |
|---|---:|
| Up | 13 |
| Down | 14 |
| Left | 25 |
| Right | 26 |
| Select | 27 |

Buttons are configured using `INPUT_PULLUP`.

## RFID User Database

The planned authentication system will use a CSV file stored on the SD card.

Example `users.csv`:

```csv
UID,Name,Role,Status
B1 F5 77 05,Admin,Admin,Active
12 34 56 78,Teacher,Teacher,Active
AB CD EF 12,Student,Student,Active
```

The example UIDs should be replaced with the actual RFID card UIDs.

The database can be maintained on a computer using Microsoft Excel and exported as **CSV UTF-8**.

## Authentication Design

The planned login process is:

1. Select a module from the home screen.
2. Choose Login.
3. Scan an RFID card.
4. Read the UID from the SD card database.
5. Verify the user's role and account status.
6. Open the appropriate menu if access is permitted.

Registration is disabled for the initial demonstration. User accounts will be assigned manually through the CSV database.

The Admin account will be predefined. Teacher accounts will require Admin authorization before activation.

## Project Status

This project is under active development.

The current hardware foundation includes TFT display operation, button navigation, RFID card scanning, UID display, and SD card logging.

Authentication, user management, and the individual module workflows are planned development milestones.

## Libraries

- Adafruit GFX Library
- Adafruit ST7789 Library
- MFRC522 Library
- ESP32 SPI Library
- ESP32 SD Library

## Development Environment

- Arduino IDE
- ESP32 Arduino Core
- ESP32 DevKit
- C++ / Arduino

## Future Goals

The goal is to develop a unified embedded Management System with RFID-based user identification, persistent SD card storage, and permission-controlled access to multiple service modules.

## License

To be decided.
