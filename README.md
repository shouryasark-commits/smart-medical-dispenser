# Smart Medical Dispenser

An ESP32-based automated pill dispenser that syncs with NTP over Wi-Fi, rotates a multi-compartment carousel via a stepper motor, actuates a servo lid, and provides OLED/buzzer/LED reminders with serial schedule entry.

## Problem
Patients and caregivers often struggle with missed or mistimed doses, especially when schedules span multiple medications and time windows, while simple alarms do not physically route or gate the right compartment.

## Goal
Build a low-cost, network-synced IoT medication dispenser that maps scheduled doses to compartments, cues the user with audio/visual feedback, controls lid access, and maintains a clear hardware/firmware record for research evaluation.

## Key Features
- **NTP-Synced Scheduling:** Uses Wi-Fi and `configTime` (configured for IST, UTC+5:30) to trigger doses against live clock time.
- **Carousel & Lid Actuation:** Combines a 28BYJ-48-style stepper stage (`2048` steps/rev) with a servo-driven lid (`144°` closed to `39°` open).
- **Dynamic Serial Queue:** Accepts medicine entries (`<qty> <name> <HH:MM> <AM/PM>`) and `CLEAR` commands over USB Serial, auto-assigning compartment indices by time-of-day brackets.
- **Multi-Modal Prompts & Toggle View:** Displays live date/time or toggles to the next scheduled pill on a 128×64 SSD1306 OLED, paired with alert/success tones and a status LED.

## Tech Stack
- **Microcontroller & Language:** ESP32 (Arduino IDE / C++ with `std::vector`) and Python Streamlit for the medicine scheduling interface
- **Libraries:** `WiFi.h`, `Wire.h`, `Adafruit_GFX.h`, `Adafruit_SSD1306.h`, `Stepper.h`, `ESP32Servo.h`
- **Hardware:** ESP32, SSD1306 OLED (`0x3C`), stepper motor + driver (`IN1`–`IN4`), servo motor, active/alert buzzer, passive buzzer, pushbuttons (confirm & toggle), blue status LED (commented IR sensor support present in sketch)

## Protocols
- **I2C:** OLED display bus (`SDA = GPIO 21`, `SCL = GPIO 22`, address `0x3C`).
- **PWM:** Servo lid actuation (`GPIO 13`, 50 Hz) and tone/buzzer signaling (`GPIO 23` passive tone; `GPIO 27` digital/alert output).
- **GPIO / Digital:** Stepper driver phase control, active-low `INPUT_PULLUP` buttons, and LED status output.
- **Wi-Fi / NTP & UART:** Network time sync (`pool.ntp.org`, `time.nist.gov`) and `115200` baud Serial Monitor schedule input.

## Pinouts

| Component / Signal | Module Pin | ESP32 GPIO | Protocol / Notes |
| :--- | :--- | :--- | :--- |
| SSD1306 OLED | `SDA` / `SCL` | `GPIO 21` / `GPIO 22` | I2C (`0x3C`), initialized via `Wire.begin(21, 22)` |
| Stepper Driver | `IN1` / `IN3` / `IN2` / `IN4` | `GPIO 19` / `GPIO 5` / `GPIO 18` / `GPIO 25` | Digital GPIO (`Stepper(2048, 19, 5, 18, 25)`) |
| Lid Servo | `PWM / SIG` | `GPIO 13` | PWM (50 Hz, `500–2400 µs` via `ESP32Servo`) |
| Alert Buzzer | `SIG` | `GPIO 27` | Digital GPIO (`OUTPUT`, active/alert toggle) |
| Passive Buzzer | `SIG` | `GPIO 23` | PWM / `tone()` (success triad) |
| Confirm Pushbutton | `PIN` | `GPIO 4` | Digital `INPUT_PULLUP` (active LOW) |
| Toggle Pushbutton | `PIN` | `GPIO 12` | Digital `INPUT_PULLUP` (active LOW) |
| Status LED | `ANODE / SIG` | `GPIO 32` | Digital GPIO (`OUTPUT`) |


## How to Run
1. Install the ESP32 Arduino core and libraries: `Adafruit GFX Library`, `Adafruit SSD1306`, `ESP32Servo`, and `Stepper` (built-in).
2. Replace the Wi-Fi credentials in the sketch (and move secrets out of tracked files before publishing).
3. Wire the hardware per the pinout table, open the `.ino` file in Arduino IDE, and flash to the ESP32.
4. Open Serial Monitor at `115200` baud and send schedules such as `2 Paracetamol 08:00 AM` (or `CLEAR` to reset).

## Visual / Output
- **Bench Build & Wiring:**
<img width="261" height="175" alt="image" src="https://github.com/user-attachments/assets/525a4e76-172d-4de1-8ccd-4c9181a31735" />

- **Python Streamlit UI:**
<img width="954" height="417" alt="image" src="https://github.com/user-attachments/assets/70c3efd1-ed53-46a9-8c19-d144aedd0a2f" />

- **CAD Designs of the dispenser done in SolidWorks:**
<img width="542" height="191" alt="image" src="https://github.com/user-attachments/assets/8d9b8fa7-0579-4b58-bfa9-d02c31d93b08" />

## System Architecture (SA Diagram)

<img width="952" height="452" alt="image" src="https://github.com/user-attachments/assets/bf7f3e70-2595-4a44-b992-ab66717e2971" />

## Results & Validation
- **Functional Check:** Verified serial schedule parsing, OLED time/next-pill toggling, stepper index transitions, servo open/close sweeps, and pushbutton lid-release flow on the bench
- **Firmware Caveats Observed in Code:** `current_compartment` is reset to `1` immediately after `rotate_stepper`, `display.setTextSize(1.99, 2.0)` passes fractional sizes, and `Serial.readStringUntil` / `delay()` calls are blocking.

## Limitations
- **Volatile State:** Schedules live in RAM (`std::vector`) and Wi-Fi credentials are hardcoded in source; reboots clear the queue.
- **No Closed-Loop Adherence Proof:** IR pill-detection logic is commented out, so lid closure confirms button press rather than verified ingestion.
- **Power & Timing Sensitivity:** Blocking delays and unverified external stepper rail isolation can cause brownouts or missed UART frames.

## Can Improve
- Persist schedules to NVS/LittleFS and provision Wi-Fi/credentials via captive portal or build-time config headers.
- Re-enable and calibrate the IR/optical sensor (or load check) for adherence logging and caregiver alerts.
- Replace `delay()` loops with non-blocking `millis()` state machines and fix post-step compartment tracking.


