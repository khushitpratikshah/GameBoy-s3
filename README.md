# GameBox S3

I built a handheld around an ESP32-S3, a 2.8-inch screen, and a joystick. This is the v11.5 firmware. It runs its own launcher with 53 games and 16 apps. Most of it works offline.

[Build write-up and full game and app lists](https://khushit.com/gamebox)

| Boot screen | Launcher | Horizon F1 | Rear wiring |
| :---: | :---: | :---: | :---: |
| [![GameBox S3 boot screen](docs/images/boot-screen.jpg)](docs/images/boot-screen.jpg) | [![Game and app launcher on the handheld](docs/images/launcher.jpg)](docs/images/launcher.jpg) | [![Horizon F1 running on the display](docs/images/horizon-f1.jpg)](docs/images/horizon-f1.jpg) | [![Battery and wiring on the back of the board](docs/images/rear-wiring.jpg)](docs/images/rear-wiring.jpg) |

## Hardware

| Part | On this build |
| --- | --- |
| MCU | ESP32-S3 N8R2 |
| Display | 2.8-inch SPI ILI9341, 320 × 240 |
| Input | Analog joystick with push switch and two buttons |
| Optional | Coin vibration motor and battery voltage sensing |

The [pin definitions](s3_gamebox_tft/src/hw/pins.h) show the GPIO assignments and notes for the optional circuits.

## Build and upload

Use [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) from the repository root. The `esp32s3` environment uses the Arduino framework and the ESP32-S3 DevKitC-1 board profile.

```sh
pio run -e esp32s3
pio run -e esp32s3 -t upload
pio device monitor -b 115200
```

## Firmware layout

- [Launcher and settings](s3_gamebox_tft/src/os)
- [Game loop and save data](s3_gamebox_tft/src/core)
- [Games](s3_gamebox_tft/src/games/registry.cpp) and [utility apps](s3_gamebox_tft/src/apps/registry.cpp)
- [Display, joystick, battery sensing, and vibration](s3_gamebox_tft/src/hw)
