# ESP32 Dual-Control Car

Firmware for a two-motor vehicle that can be driven in two ways at once:

- **From a phone:** the ESP32 opens its own Wi-Fi network and serves a control page, so no app or router is needed.
- **From a remote:** a second ESP32 sends joystick values over ESP-NOW.

## What the code does

- **Soft start:** motor speed ramps towards the target in small steps every 10 ms instead of jumping, which reduces jerks.
- **Dead zone:** PWM values below 30 are cut to zero, because the motors only whine at that level.
- **Differential steering:** joystick X and Y are mixed into left and right motor speeds.

## Wiring (L298N)

| L298N | ESP32 GPIO |
|---|---|
| ENA, IN1, IN2 | 21, 22, 23 |
| ENB, IN3, IN4 | 5, 18, 19 |

## Run it

1. Install the ESP32 board package, version 3.x, in the Arduino IDE.
2. Open `esp32-dual-control-car/esp32-dual-control-car.ino` and change `AP_PASS`.
3. Upload it, join the `ESP32-Car` network and open `http://192.168.4.1`.

The remote must send a struct of two `int` values, `x` and `y`. Its firmware is not in this repository.

## Known limits

There is no signal-loss timeout yet. If the connection drops while driving, the car keeps its last command.
