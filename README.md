# Toy Tank

A small two-track tank driven from a phone. A Seeed XIAO ESP32C6 creates its own Wi-Fi
network and serves the control page, so no app, router or internet is needed.

- Two sliders, one per track, forward and reverse
- Headlights on/off
- Engine sound on/off: a lumpy diesel idle when parked; higher revs and
  clanking tracks when moving
- Stops by itself if the phone disconnects, locks or goes out of range

## Parts

| Part | Notes |
|---|---|
| Seeed XIAO ESP32C6 | has the LiPo charger on board |
| DRV8833 module (HW-627) | dual motor driver, works directly from one LiPo cell; [picture](<hardware/Motor driver DRV8833.png>) |
| 2 DC gear motors | 3–6 V, e.g. N20; stall current below about 1.5 A |
| MAX98357A module | I2S amplifier; the ESP32-C6 has no analog audio output |
| Speaker | 4 or 8 Ω, 2–3 W; a small enclosure makes it much louder |
| 2 white LEDs + 2 resistors | 47–100 Ω, one resistor per LED |
| 1S LiPo (3.7 V) | about 500–1500 mAh, **with a protection circuit** |
| Power switch, 470 µF capacitor | |

## Wiring

### Power

```
LiPo + ── switch ──┬── XIAO BAT+ pad
                   ├── DRV8833 VCC (470 µF from VCC to GND, close to the module)
                   └── MAX98357A VIN
LiPo − ── common GND: XIAO BAT− pad, DRV8833, MAX98357A
```

The BAT pads are on the back of the XIAO. According to Seeed, minus is the pad
near the D8 marking and plus the one near D5. Check with a meter before soldering.

Motors and amplifier take their current straight from the battery, not through
the XIAO. Do not power them from its 5V pin (dead on battery) or 3V3 pin (too weak).

**Charging:** plug USB into the XIAO with the tank's switch **on** (when off, the
battery is disconnected from the charger). It charges at about 120 mA, so a
1000 mAh cell takes roughly 9–10 hours. The red LED flashes while charging and
goes out when full. Do not drive while charging.

> **LiPo safety**
> - Use a single 3.7 V cell (4.2 V when full) only. Two cells in series would
>   destroy the board.
> - The firmware does not measure the battery. Use a cell with a protection
>   circuit, and switch the tank off after play.
> - Check polarity before connecting; LiPo connectors are not standardised.
> - Do not leave a charging battery unattended.

### Signals

| XIAO pin | GPIO | Goes to |
|---|---|---|
| D0 | 0 | DRV8833 IN1 (left motor) |
| D1 | 1 | DRV8833 IN2 (left motor) |
| D2 | 2 | DRV8833 IN3 (right motor) |
| D3 | 21 | DRV8833 IN4 (right motor) |
| D4 | 22 | MAX98357A BCLK |
| D5 | 23 | MAX98357A LRC |
| D10 | 18 | MAX98357A DIN |
| D9 | 20 | both LEDs: D9 → resistor → LED → GND, once per LED |
| 3V3 | | DRV8833 EEP (sleep input; the driver is off while it is low) |

The left motor connects to OUT1/OUT2, the right one to OUT3/OUT4, the speaker to
the amplifier's + and − (neither speaker wire may touch GND). ULT is the driver's
fault output and stays unconnected. Other DRV8833 modules may call these pins
AIN/BIN, AO/BO, VM and SLP.

The pins can be changed in menuconfig, which uses GPIO numbers, not D numbers.
D8 (GPIO19) is free. D6 and D7 are best left alone: they are the serial port, and
D6 carries boot messages. GPIO3 and GPIO14 control the XIAO's antenna switch; the
firmware selects the built-in antenna.

## Build and flash

Needs [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/get-started/)
v6.x (developed with v6.1.1). In an ESP-IDF terminal:

```sh
idf.py set-target esp32c6
idf.py menuconfig          # optional, see Settings
idf.py -p PORT flash monitor
```

Replace `PORT` with the serial port, such as `COM5` or `/dev/ttyACM0`. If the
board is not detected, hold BOOT while plugging it in. Do the first run with the
tracks off the ground.

## Drive

1. Switch the tank on and join the Wi-Fi network **ToyTank**, password
   **toytank123**.
2. If the phone warns that the network has no internet, choose to stay connected.
3. Open **http://192.168.4.1** (type the `http://`).

Drag a slider up for forward and down for reverse. Letting go returns it to zero
and stops that track. Move both together to go straight, or in opposite directions
to turn on the spot. The page works in portrait and landscape.

Several phones can be connected at once; the last drive command wins.

## Settings

`idf.py menuconfig` → **Toy Tank**:

| Setting | Default | |
|---|---|---|
| SSID, password, channel | ToyTank, toytank123, 6 | change the password |
| Transmit power | 15 dBm | |
| Pins | see Wiring | |
| Reverse left/right motor | off | |
| Minimum duty | 30 % | power at which the tracks just start to turn |
| Failsafe timeout | 600 ms | motors stop after this long without a command |
| Sound volume | 80 % | |

## Troubleshooting

| Problem | Try |
|---|---|
| A track runs backwards | set "Reverse … motor", or swap that motor's two wires |
| Tracks hum but do not move at low power | raise the minimum duty |
| Motors never move | the driver's EEP pin must be at 3.3 V; check that all grounds are connected |
| Tank resets when starting to move | charge the battery; add the 470 µF capacitor; use short, thick battery wires |
| Page does not load | turn off mobile data, and make sure the address starts with `http://` |
| Wi-Fi weak or drops out | keep metal, the battery and motors away from the XIAO's antenna |
| LEDs are dim | use smaller resistors (not below 47 Ω), or drive them from the battery through a transistor |

## Code

| File | |
|---|---|
| [main/index.html](main/index.html) | control page, embedded in the firmware |
| [main/web.c](main/web.c) | HTTP server and WebSocket commands |
| [main/wifi_ap.c](main/wifi_ap.c) | access point |
| [main/motors.c](main/motors.c) | motor PWM, ramping, failsafe |
| [main/engine_synth.c](main/engine_synth.c) | engine and track sound generator |
| [main/sound.c](main/sound.c) | plays the generated sound over I2S |
| [main/lights.c](main/lights.c) | headlights |

The page talks to the tank over a WebSocket at `/ws` with short text messages:

| Message | Meaning |
|---|---|
| `m <left> <right>` | track power, −100 to 100; repeat while moving |
| `l <0\|1>` | lights |
| `s <0\|1>` | sound |
| `p` | ping |

`l`, `s` and `p` are answered with `<lights> <sound>`, for example `1 0`.
