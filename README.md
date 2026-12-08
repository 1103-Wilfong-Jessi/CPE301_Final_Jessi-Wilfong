# Automated Freshwater Aquarium Temperature and Assisted Feeding Controller

**CPE 301_Final Project**
**Team 10**
**Author:** Jessi Wilfong

---

## Project Demo & Circuit Media
- [Video Demo(Google Drive)](https://drive.google.com/drive/folders/1Ij1fTIiqm9hJNQpsS_9rTJUP9RQGHTuz?usp=sharing)

## Project Description

This project is an embedded system that monitors the temperature of a freshwater aquarium, alerts the user when the temperature goes out of the safe range, and reminds the user to feed the fish on a daily schedule. It is built on an Arduino Mega 2560 and uses a DHT11 temperature/humidity sensor, a DS1307 real-time clock, an LCD screen, four LEDs, three push buttons, a passive buzzer, and two 10K potentiometers.

The system runs a five-state machine:

- **OFF**           system powered down, no LEDs, no display
- **IDLE**          green LED, monitoring temperature
- **ACTIVE: HOT**   red LED, temperature above the safe band
- **ACTIVE: COLD**  blue LED, temperature below the safe band
- **ERROR**         white LED, sensor failure detected

A feeding alarm sounds at a set time each day, and the start button is implemented as a hardware interrupt to wake the system and silence the alarm.

### Why this matters

Maintaining a healthy freshwater aquarium requires consistent temperature and feeding. Rapid temperature causes stress in fish and can be fatal, and inconsistent feeding causes ammonia spikes or starvation. Manual monitoring is unreliable. An embedded controller can sample every few seconds, react instantly, and run continuously with minimal power. This is all created at a fraction of the cost of commercial aquarium controllers.

---

## Hardware

| Component | Quantity | Purpose |
| :--- | :--- | :--- |
| Arduino Mega 2560 | 1 | Main microcontroller |
| DHT11 temperature/humidity sensor | 1 | Reads ambient temperature |
| DS1307 RTC module | 1 | Real-time clock for timestamps and feeding schedule |
| LCD1602 display | 1 | Displays state and live readings |
| LEDs (green, red, blue, white) | 4 | One per state |
| Push buttons | 3 | Start / Reset / Off |
| Passive buzzer | 1 | Feeding alarm |
| 10K potentiometer | 2 | Simulated temperature input for demonstration and 1 for controlling visibility on LCD |
| 220Ω resistors | 4 | Current limiting for LEDs |
| Jumper wires | 42 | To wire the components together |
| Breadboard | 1 | Holds the wiring, buttons, LEDs, and potentiometers |

### Pin Map

| Component | Signal | Pin |
| :--- | :--- | :--- |
| Green LED (IDLE) | anode | 9 (PH6) |
| Red LED (HOT) | anode | 10 (PB4) |
| Blue LED (COLD) | anode | 13 (PB7) |
| White LED (ERROR) | anode | 4 (PG5) |
| Start button | one leg | 2 (PE4, INT0) |
| Reset button | one leg | 3 (PE5) |
| Off button | one leg | 22 (PA0) |
| Potentiometer | wiper | A0 (PF0) |
| DHT11 | DATA | A1 (PF1) |
| Buzzer | + | A2 (PF2) |
| LCD | RS / E | 12 / 11 |
| LCD | D4–D7 | 5, 6, 7, 8 |
| RTC | SDA / SCL | 20 / 21 |

---

## Software

### Libraries

The project uses the following libraries:

- `Wire` : I2C communication with the RTC
- `RTClib` by Adafruit : DS1307 real-time clock
- `LiquidCrystal` : LCD1602 in 4-bit mode
- `DHT sensor library` by Adafruit : DHT11 sensor
- `Adafruit Unified Sensor` : dependency for DHT library

### Register-Level Implementation

Since the project banned certain functions, they were replaced with direct register-level code:

| Banned function | Replacement |
| :--- | :--- |
| `pinMode()` | `DDRx` register bit writes |
| `digitalWrite()` | `PORTx` register bit manipulation |
| `digitalRead()` | `PINx` register reads |
| `analogRead()` | Manual ADC configuration (`ADMUX`, `ADCSRA`, `ADCL`, `ADCH`) |
| `delay()` | `millis()`-based non-blocking scheduling |
| `Serial.begin()` | `UCSR0A`, `UBRR0`, `UCSR0B`, `UCSR0C` register writes |
| `Serial.print()` / `Serial.println()` | Custom `txChar()`, `txStr()`, `txUInt()`, `txFloat1()` helpers writing directly to `UDR0` |

The Start button uses `attachInterrupt()` on pin 2 (INT0)
