# FocusDock

A compact, customizable Pomodoro timer built around the Seeed Studio XIAO ESP32-C3, a 2.25-inch TFT display, mechanical keyboard switches, and a rotary encoder. FocusDock is a custom electronics and 3D-printing project designed to make staying focused a little easier. It combines a dedicated timer interface with physical controls, audible notifications, and a custom-designed enclosure.

## Overview

FocusDock is a standalone productivity device designed around the Pomodoro technique.

Instead of relying on a phone or computer to manage focus sessions, FocusDock provides a dedicated physical interface. Users can interact with the timer through two mechanical switches and a rotary encoder, while a TFT display provides session information and visual feedback.

The project combines custom PCB design in KiCad, enclosure design in SOLIDWORKS, and embedded firmware development using Arduino C++.

## Renders

### Schematic
<img width="1476" height="767" alt="Screenshot 2026-12-11 125143" src="https://github.com/user-attachments/assets/58906d32-7fae-4bc0-9067-e49e310536af" />


### PCB Design
<img width="1227" height="807" alt="image" src="https://github.com/user-attachments/assets/abf5380e-2831-4761-97c0-e7c3385067a6" />


### Assembly
<img width="1155" height="930" alt="image" src="https://github.com/user-attachments/assets/79c70274-a3ec-4d31-a80b-eb1c41c6b8d7" />



---

## Features

- **Pomodoro Timer:** Dedicated focus and break sessions.
- **TFT Display:** A 2.25-inch colour display for timer information and interface elements.
- **Mechanical Switches:** Two MX-style switches for physical controls.
- **Rotary Encoder:** EC11 rotary encoder for menu navigation and adjustments.
- **Audible Notifications:** A 3.3V piezo buzzer for session completion notifications.
- **Custom PCB:** Designed in KiCad to integrate the electronics.
- **Custom Enclosure:** A 3D-printed enclosure designed to house the PCB and peripherals.
- **XIAO ESP32-C3:** Compact microcontroller with built-in Wi-Fi and Bluetooth capabilities.

---

## Bill of Materials (BOM)

The component selection follows the general hardware configuration used in Hack Club BLARE projects.

The table below lists the quantities required for FocusDock, rather than the larger quantities sometimes supplied in BLARE kits.

| Component | Quantity | Specifications | Source |
|---|---:|---|---|
| Seeed Studio XIAO ESP32-C3 | 1 | Main microcontroller | [Seeed Studio](https://www.seeedstudio.com/Seeed-XIAO-ESP32C3-p-5431.html) |
| TFT Display | 1 | 2.25-inch ST7789, SPI, 76 × 284 resolution, 8-pin | [ESP32s](https://esp32s.com/product/2-25-inch-tft-lcd-small-screen-module-st7789-screen-76284-module-full-viewing-angle-spi-color-screen-8-pin-blue-board-module/) |
| MX-Style Mechanical Switches | 2 | 5-pin mechanical switches | [LumeKeebs](https://lumekeebs.com/collections/switches/products/outemu-jing-silent-linear-switches-10pcs) |
| Blank DSA Keycaps | 2 | White, 1U blank DSA keycaps | [BeeKeeb](https://shop.beekeeb.com/products/dsa-1u-keycaps) |
| EC11 Rotary Encoder | 1 | ALPS EC11E18244AU, integrated push switch | [Newark](https://canada.newark.com/alps-alpine/ec11e18244au/encoder-vertical-11mm-36det-18ppr/dp/75T6685) |
| Piezo Buzzer | 1 | TDK PS1240P02BT, 3V externally driven piezo sounder | [DigiKey](https://www.digikey.com/en/products/detail/tdk/PS1240P02BT/935924) |
| Male Pin Header | 1 | 1 × 8, 2.54mm pitch | [DigiKey](https://www.digikey.com/en/products/detail/same-sky-formerly-cui-devices/SSK01-MPH-254-A8/28772164) |
| Female-to-Female Jumper Wires | 8 | 20cm, 2.54mm pitch | [ServoCity](https://www.servocity.com/female-to-female-jumper-wire-multicolor-20cm-length-40-pack/) |
| M3 Heat-Set Inserts | 4 | M3 × 5 × 4mm brass inserts | [KB-3D](https://kb-3d.com/store/inserts-fasteners-adhesives/278-brass-heat-set-threaded-insert-for-plastic-m3x5x4mm.html) |
| M3 Screws | 4 | M3 × 16mm enclosure mounting screws | [Sayal Electronics](https://secure.sayal.com/STORE4/prodetails.php?SKU=274780) |
| Custom PCB | 1 | Custom-designed circuit board | [JLCPCB](https://jlcpcb.com/) |
| 3D-Printed Enclosure | 1 set | Custom-designed top and bottom enclosure | Custom 3D-print |
| Rotary Encoder Knob | 1 | EC11-compatible knob, if printed separately | Custom 3D-print |



## PCB Design

The PCB is designed in KiCad and serves as the central connection point for the XIAO ESP32-C3, display, mechanical switches, rotary encoder, and buzzer.

The design is intended to keep wiring organized and minimize unnecessary connections between individual components.

### PCB Layout

![FocusDock PCB Layout](images/focusdock-pcb.png)

### Schematic

![FocusDock Schematic](images/focusdock-schematic.png)

---

## Display Connections

The TFT display uses an SPI interface.

The following connections describe the intended display wiring. Final GPIO assignments should match the PCB layout and firmware configuration.

| TFT Pin | Connection |
|---|---|
| GND | GND |
| VCC | 3.3V |
| SCL | SPI Clock (SCK) |
| SDA | SPI Data (MOSI) |
| RST | 3.3V |
| DC | Configured GPIO |
| CS | Configured GPIO |
| BL | GND |

The BL pin on the selected display configuration is active-low. 

---

## Firmware

FocusDock's firmware is being developed in Arduino C++ using the Arduino IDE. The firmware handles timer management, display updates, physical inputs, and audible notifications.

### Planned Functionality

- Focus and break session management.
- Start, pause, and resume controls.
- Countdown timer displayed on the TFT.
- Rotary encoder menu navigation.
- Session adjustments and selection.
- Mechanical switch input handling.
- Audible notifications when a session ends.
- Non-blocking timer operation using `millis()`.

### Development Environment

- Arduino IDE
- Arduino C++
- Seeed Studio XIAO ESP32-C3 board package
- Adafruit GFX Library
- Adafruit ST7789 Library

### Getting Started

1. Install the Arduino IDE.
2. Install the ESP32 board support package required for the XIAO ESP32-C3.
3. Install the required display libraries.
4. Connect the XIAO ESP32-C3 to your computer.
5. Open the firmware project in the `Firmware/` directory.
6. Select the Seeed XIAO ESP32C3 board.
7. Compile and upload the firmware.

---

## Enclosure Design

The enclosure is custom-designed to accommodate the PCB, TFT display, mechanical switches, and rotary encoder.

It is designed in SOLIDWORKS and manufactured using FDM 3D printing.

### Enclosure Specifications

- Custom top and bottom enclosure.
- Four M3 × 5 × 4mm heat-set inserts.
- Four M3 × 16mm mounting screws.
- Dedicated mounting points for the PCB.
- Openings for the TFT display, switches, and rotary encoder.

### CAD Renders

![FocusDock Enclosure](images/focusdock-enclosure.png)

### Completed Assembly

![FocusDock Assembly](images/focusdock-assembly.png)

---

## Repository Structure

```text
FocusDock/
│
├── CAD/
│   ├── FocusDock.step
│   └── Source/
│
├── PCB/
│   ├── FocusDock.kicad_pro
│   ├── FocusDock.kicad_sch
│   ├── FocusDock.kicad_pcb
│   └── BOM.csv
│
├── Firmware/
│   └── FocusDock.ino
│
├── images/
│   ├── focusdock-pcb.png
│   ├── focusdock-schematic.png
│   ├── focusdock-enclosure.png
│   └── focusdock-assembly.png
│
└── README.md
```

---

## Project Status

**Status: In Development**

FocusDock is currently under development.

The project involves custom PCB design, enclosure modelling, component integration, and firmware development.

Hardware testing, firmware validation, and final assembly will be documented as the project progresses.

---

## Acknowledgements

- **Hack Club Half-Life:** For providing the opportunity and resources to explore electronics, PCB design, and hardware development.
- **Adafruit:** For the open-source display libraries.

