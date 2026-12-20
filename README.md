# RC Tamiya CT 32 T

A 4-wheel-drive RC car built around an **ESP32**. You drive it from a phone's web browser over Wi-Fi, with no app to install. The ESP32 makes its own Wi-Fi network (access point mode) and serves a landscape control page with an analog stick.

| | |
|---|---|
| Wi-Fi name (SSID) | `RC Tamiya CT 32 T` |
| Password | none (open network) |
| Control page | <http://10.10.10.10> |
| Drive | 4 motors, tank steering (left side and right side driven separately) |
| Sketch | [`RC_Tamiya_CT32T/RC_Tamiya_CT32T.ino`](RC_Tamiya_CT32T/RC_Tamiya_CT32T.ino) |

## The car

<table>
  <tr>
    <th>Finished build</th>
    <th>Driving demo</th>
  </tr>
  <tr>
    <td align="center" valign="top">
      <img src="assets/car.jpg" alt="The finished RC Tamiya CT 32 T: acrylic chassis, 4 BO motors, LiPo battery, MT3608, TP4056, TB6612FNG and ESP32 on a perfboard" width="360">
    </td>
    <td align="center" valign="top">
      <a href="assets/demo.mp4"><img src="assets/demo-preview.gif" alt="RC car driving demo, click to play the full video" width="270"></a>
      <br>
      <sub>▶ <a href="assets/demo.mp4">Play the full video (1 min, MP4)</a></sub>
    </td>
  </tr>
</table>

### Driving demo video

https://github.com/user-attachments/assets/2b7e219f-d0a9-44f9-8f8e-c44694ebca0e

<sub>Video not playing here? <a href="assets/demo.mp4">Open the MP4 from the repo</a> (1 min, 8 MB).</sub>

---

## Contents

1. [Features](#1-features)
2. [Parts list](#2-parts-list)
3. [How it works](#3-how-it-works)
4. [Power system](#4-power-system)
5. [Pin mapping](#5-pin-mapping)
6. [Wiring, step by step](#6-wiring-step-by-step)
7. [Installing the software](#7-installing-the-software)
8. [First power-up and testing](#8-first-power-up-and-testing)
9. [Driving the car](#9-driving-the-car)
10. [Settings you can change](#10-settings-you-can-change)
11. [Troubleshooting](#11-troubleshooting)
12. [Safety notes](#12-safety-notes)
13. [Project files](#13-project-files)

---

## 1. Features

- **Wi-Fi access point.** The car makes its own network, so no router is needed. It is open (no password) and uses the fixed address `10.10.10.10`.
- **Web control page.** It works in any phone browser (iPhone Safari, Android Chrome) and on a laptop.
- **Always landscape.** If the phone is held upright, the page rotates itself, so you just turn the phone sideways.
- **Analog stick** with two driving modes:
  - **Smooth:** diagonals give curved turns, and pure left/right spins on the spot.
  - **4-way:** straight forward/reverse or spin only, like a D-pad but with variable speed.
- **Tank steering**, as you specified:
  - **Turn right:** left motors forward, right motors reverse.
  - **Turn left:** left motors reverse, right motors forward.
- **Speed ramp.** The car starts smoothly, taking 0.5 s from 0 to full speed, and stops faster (0.25 s). When it changes direction it slows to zero first, then speeds up the other way.
- **TURBO button.** Hold it with your right thumb while driving with the stick, and forward/reverse jump to full power. Let go and the car returns to your slider speed. Spins aren't boosted, so they stay controllable.
- **Failsafe.** If the phone stops sending commands for 0.6 s (screen locked, out of range, browser switched), the car stops by itself.
- **Status LED.** The blue LED on the ESP32 blinks while it waits for a phone and stays on once a phone is connected.
- **Battery level (optional).** The control page shows the voltage and percentage.
- **Silent motors.** The motor PWM runs at 20 kHz, above hearing, so there is no whine.
- **Nothing extra to install.** The sketch only uses libraries that come with the ESP32 board package.

---

## 2. Parts list

### Main parts (pictures are in this folder)

| # | Part | Qty | Job in the car | Picture |
|---|---|---|---|---|
| 1 | **ESP32 DevKit, ESP-WROOM-32** (30-pin) | 1 | Brain: Wi-Fi access point, web server, motor control | [eps32-wroom-32.png](eps32-wroom-32.png) |
| 2 | **TB6612FNG** dual motor driver module | 1 | Drives the left side (channel A) and the right side (channel B) | [TB6612FNG.jpg](TB6612FNG.jpg) |
| 3 | **BO gear motor with wheel** (3–6 V, yellow) | 4 | Drive wheels: 2 left, 2 right | [BO Gear Motor 4 Pcs.jpg](BO%20Gear%20Motor%204%20Pcs.jpg) |
| 4 | **LiPo battery 606090**, 3.7 V 5000 mAh, 1 cell | 1 | Power source | [606090 battery.jpg](606090%20battery.jpg) (photo shows the 4000 mAh version; the car uses 5000 mAh) |
| 5 | **TP4056 charger module** (USB-C, with protection, has `OUT+/OUT-`) | 1 | Charges the battery and protects it from over-discharge, over-current and short circuit | [TP-4056.png](TP-4056.png) |
| 6 | **MT3608 boost converter** | 1 | Raises 3.0–4.2 V from the battery to a steady **5.0 V** for the motors and the ESP32 | [MT3608.jpg](MT3608.jpg) |

### Small extra parts (recommended)

| Part | Qty | Why |
|---|---|---|
| Slide/toggle switch (rated 2 A or more) | 1 | Main power on/off, fitted between the TP4056 `OUT+` and the MT3608 `VIN+` |
| Electrolytic capacitor, **470–1000 µF, 10 V or more** | 1 | Across the MT3608 output. Stops the ESP32 resetting when the motors start |
| Ceramic capacitor 100 nF (0.1 µF) | 4 | Optional: one across the terminals of each motor to cut electrical noise |
| Resistor **100 kΩ** | 2 | Optional: battery voltage monitor |
| Ceramic capacitor **100 nF – 1 µF** | 1 | Optional, goes with the battery monitor: D34 to GND, steadies the reading |
| Jumper wires / silicone wire (22–24 AWG for signals, 20–22 AWG for power and motors) | – | Wiring |
| Chassis, screws, double-sided tape | – | Mounting |
| Multimeter | 1 | **Needed** to set the MT3608 output voltage |

### Key ratings to keep in mind

| Part | Rating |
|---|---|
| LiPo 606090 | 3.7 V nominal, 4.2 V full, about 3.0 V empty; 5000 mAh |
| TP4056 | 1 A charging (default), protection trips at about 3 A load |
| MT3608 | Input 2–24 V, output up to 28 V (**adjustable, set it first!**), switch limit about 2 A |
| TB6612FNG | VM 2.5–13.5 V, about 1.2 A continuous / 3.2 A peak **per channel**, logic VCC 2.7–5.5 V |
| BO motor | 3–6 V; about 150–250 mA running, up to about 1 A stalled (each) |
| ESP32 DevKit | `VIN` 5 V (onboard 3.3 V regulator); GPIOs are **3.3 V only** |

---

## 3. How it works

```
 ┌───────────┐   Wi-Fi (open AP)   ┌──────────────────────────────┐
 │  Phone    │ ──────────────────► │ ESP32                        │
 │  browser  │  GET /cmd?l=..&r=.. │  • Wi-Fi access point        │
 │  10.10.   │ ◄────────────────── │    10.10.10.10               │
 │  10.10    │  {"v":3.95,"p":72}  │  • web server (port 80)      │
 └───────────┘                     │  • speed ramp + failsafe     │
                                   │  • 20 kHz PWM                │
                                   └──────────────┬───────────────┘
                                                  │ PWMA/AIN1/AIN2  PWMB/BIN1/BIN2  STBY
                                                  ▼
                                   ┌──────────────────────────────┐
                                   │ TB6612FNG                    │
                                   │  Channel A ──► LEFT motors   │
                                   │               (front + rear) │
                                   │  Channel B ──► RIGHT motors  │
                                   │               (front + rear) │
                                   └──────────────────────────────┘
```

1. The phone page turns the stick position into two numbers: **left side** and **right side** speed, each from **-255 to +255** (negative means reverse).
2. While you drive, the page sends them about **8 times a second** (`/cmd?l=…&r=…`). While you're stopped it sends once a second to keep the connection alive.
3. The ESP32 doesn't jump to the new speed. Every 10 ms it moves the actual motor speed a small step toward the requested speed. That is the **ramp**.
4. If no command arrives for 600 ms, the requested speed becomes 0 (the **failsafe**) and the car ramps down to a stop.

### Steering table

| Stick | Left motors | Right motors | Result |
|---|---|---|---|
| Up | Forward | Forward | Drives forward |
| Down | Reverse | Reverse | Drives backward |
| Right | **Forward** | **Reverse** | Spins right on the spot |
| Left | **Reverse** | **Forward** | Spins left on the spot |
| Up-right (Smooth mode) | Forward, fast | Forward, slower | Curves right |
| Up-left (Smooth mode) | Forward, slower | Forward, fast | Curves left |
| Centre / released | Stop | Stop | Ramps down to a stop |

---

## 4. Power system

```
                    USB-C (charging only)
                           │
  ┌──────────────┐   ┌─────┴───────┐        ┌──────────┐       ┌──────────────┐
  │ LiPo 606090  │   │   TP4056    │ OUT+   │  SWITCH  │ VIN+  │    MT3608    │ VOUT+ (5.0 V)
  │ 3.7V 5000mAh │═══│ B+      OUT+├────────┤  ON/OFF  ├───────┤VIN+     VOUT+├────┬──────────► TB6612 VM
  │  red  (+) ───┼───┤B+           │        └──────────┘       │              │    │
  │  black(-) ───┼───┤B-       OUT-├───────────────────────────┤VIN-     VOUT-├─┐  ├──────────► ESP32 VIN
  └──────────────┘   └─────────────┘                           └──────────────┘ │  │
                                                                               │ ═╧═ 470–1000 µF
                                                                               │ ─┬─ (+ to 5 V)
                                                                               │  │
                                     COMMON GROUND ────────────────────────────┴──┴──► TB6612 GND
                                                                                     ► ESP32 GND
```

### Why it's built this way

- **The TP4056 sits between the battery and everything else.** Its protection chips cut the power if the battery drops too low (about 2.5 V) or the current is too high. That protects the LiPo.
- **The MT3608 gives a steady 5.0 V** that doesn't sag as the battery drains from 4.2 V to 3.3 V, so the car's speed stays the same over the whole charge.
- **One 5 V rail feeds both the motors (`VM`) and the ESP32 (`VIN`).** The ESP32's own regulator turns 5 V into 3.3 V. The TB6612's logic side (`VCC`) gets 3.3 V from the ESP32.
- **The big capacitor** covers the current spike when the motors start. The speed ramp helps too.

### Setting the MT3608 (do this first!)

> ⚠️ **The MT3608 can output up to 28 V and often comes set high. Connecting it unadjusted can destroy the ESP32 immediately.**

1. Connect **only** the battery (through the TP4056 `OUT+/OUT-`) to the MT3608 `VIN+/VIN-`. Connect nothing to the output.
2. Put a multimeter on `VOUT+` / `VOUT-`.
3. Turn the small brass screw on the blue trimmer. On most boards, **counter-clockwise lowers the voltage**. It may take 10–20 turns before the reading starts to change.
4. Set it to **5.0 V** (anywhere from 4.9 to 5.1 V is fine).
5. Only then connect the TB6612 `VM` and the ESP32 `VIN`.

> 💡 BO motors are rated up to 6 V. You can set **5.5–6.0 V** for more speed. The ESP32 `VIN` accepts that too, but its regulator gets warmer. Never go above 6 V.

### Charging

- Plug a USB-C charger into the TP4056. The **red LED** means charging and the **blue/green LED** means full.
- A 5000 mAh battery takes about **5½–6½ hours** from empty at 1 A.
- **Turn the power switch OFF while charging.** That way all the charging current goes to the battery and the charger can tell correctly when it is full.

---

## 5. Pin mapping

### Wiring diagram

![RC Tamiya CT 32 T wiring diagram](docs/wiring.svg)

*Full-size image: [docs/wiring.png](docs/wiring.png) (good for printing) · editable source: [docs/wiring.svg](docs/wiring.svg).*
*Tags with the same name are connected: every **+5V** tag is MT3608 VOUT+, every **BAT+** tag is TP4056 OUT+, and every ground symbol is the common GND.*

### ESP32 → TB6612FNG

| ESP32 pin (board label) | GPIO | TB6612FNG pin | Function |
|---|---|---|---|
| D25 | GPIO25 | **PWMA** | Left side speed (PWM 20 kHz) |
| D26 | GPIO26 | **AIN1** | Left side direction |
| D27 | GPIO27 | **AIN2** | Left side direction |
| D23 | GPIO23 | **PWMB** | Right side speed (PWM 20 kHz) |
| D22 | GPIO22 | **BIN1** | Right side direction |
| D21 | GPIO21 | **BIN2** | Right side direction |
| D19 | GPIO19 | **STBY** | Driver enable (HIGH = on) |
| 3V3 | – | **VCC** | Driver logic power (3.3 V) |
| GND | – | **GND** | Common ground |

These pins were chosen to avoid the ESP32's boot-sensitive pins (GPIO 0, 2, 5, 12, 15), so the motors can't twitch at power-on and uploads aren't blocked.

### TB6612FNG → motors and power

| TB6612FNG pin | Connects to |
|---|---|
| **VM** | MT3608 `VOUT+` (5.0 V) |
| **VCC** | ESP32 `3V3` |
| **GND** (any of the GND pins) | Common ground |
| **A01** | Left-front motor terminal 1 **and** left-rear motor terminal 1 |
| **A02** | Left-front motor terminal 2 **and** left-rear motor terminal 2 |
| **B01** | Right-front motor terminal 1 **and** right-rear motor terminal 1 |
| **B02** | Right-front motor terminal 2 **and** right-rear motor terminal 2 |

### Power connections

| From | To |
|---|---|
| Battery red (+) | TP4056 **B+** |
| Battery black (−) | TP4056 **B−** |
| TP4056 **OUT+** | Switch → MT3608 **VIN+** |
| TP4056 **OUT−** | MT3608 **VIN−** |
| MT3608 **VOUT+** (5.0 V) | TB6612 **VM** and ESP32 **VIN** (+ capacitor +) |
| MT3608 **VOUT−** | Common ground: TB6612 GND, ESP32 GND (+ capacitor −) |

### Other ESP32 pins used

| ESP32 pin | GPIO | Use |
|---|---|---|
| (onboard) | GPIO2 | Blue status LED: blinking = waiting, steady = phone connected |
| D34 | GPIO34 | Battery voltage input (optional, through the divider below) |

### Optional battery monitor

```
 TP4056 OUT+ ──[ 100 kΩ ]──┬──[ 100 kΩ ]── GND
                           │
                           ├──|| 100 nF – 1 µF ── GND   (recommended)
                           │
                        ESP32 D34 (GPIO34)
```

The divider halves the battery voltage (4.2 V becomes 2.1 V) so it is safe for the 3.3 V ESP32 input. It draws only about 20 µA. If you don't fit it, set `BATTERY_MONITOR = false` in the sketch. Otherwise the page shows a meaningless reading, or "n/a".

The **capacitor from D34 to GND** (any ceramic 100 nF – 1 µF) steadies the reading. Without it, Wi-Fi and motor switching noise make each sample wobble.

#### How the battery % is worked out

A LiPo's voltage drops 0.1–0.3 V while the motors pull current and comes back when they stop. Reading it naively makes the % jump up and down. The sketch avoids that:

1. **Measures only when the car is standing still.** The reading pauses while you drive and resumes once the motors have been stopped for 3 s (`VBAT_REST_MS`). While driving, the page keeps showing the last value.
2. **Ignores noise spikes.** Each measurement takes 32 samples, drops the 8 highest and 8 lowest, and averages the rest.
3. **Averages slowly.** The voltage is averaged over about 20 s (`VBAT_SMOOTH_S`).
4. **Allows for the ESP32's own load.** Even standing still, the ESP32 and Wi-Fi draw about 0.2 A from the cell through the MT3608, which pulls it about 0.06 V lower (measured: 4.19 V before Wi-Fi starts, 4.15 V after). The table below is for a cell with no load, so `VBAT_LOAD_COMP` (0.06 V) is added back before the lookup. Without it a full cell shows only 85–90 %.
5. **Uses a real LiPo curve.** The voltage is turned into % with a LiPo discharge table instead of a straight line from 3.3 V to 4.2 V, so 50 % really means about half.
6. **Shows steps of 5 % that only go down.** The % only goes back up if it rises by 10 % or more (`VBAT_RISE_PCT`), which happens when charging.

Because of steps 1 and 3, the % updates slowly, a few seconds after you stop. That's expected. If the page's voltage differs from a multimeter at TP4056 `OUT+`, set `VBAT_CAL` to *multimeter ÷ page*, for example `4.02 / 3.96 = 1.015`. The sketch also prints the reading on the Serial Monitor (115200 baud) every 5 s; set `VBAT_LOG = false` to turn that off. If a full battery still shows less than 100 %, raise `VBAT_LOAD_COMP` a little (for example 0.08).

The page draws a battery icon whose fill matches the %: green above 50 %, orange down to 20 %, red below.

### Complete wiring overview

```
                         ┌─────────────────────────────┐
                         │       ESP32 DevKit          │
   MT3608 5.0V ─────────►│ VIN                     D23 ├──────────► PWMB ┐
   GND ─────────────────►│ GND                     D22 ├──────────► BIN1 │
                         │                         D21 ├──────────► BIN2 │
   (divider) ───────────►│ D34                     D19 ├──────────► STBY │   TB6612FNG
                         │                             │                 │
                         │ D25 ├───────────────────────┼──────────► PWMA │   A01/A02 ═► LEFT  motors (x2)
                         │ D26 ├───────────────────────┼──────────► AIN1 │   B01/B02 ═► RIGHT motors (x2)
                         │ D27 ├───────────────────────┼──────────► AIN2 │
                         │                         3V3 ├──────────► VCC  │   VM ◄═ MT3608 5.0V
                         │                         GND ├──────────► GND  ┘
                         └─────────────────────────────┘
```

---

## 6. Wiring, step by step

> Do all wiring with the **battery unplugged** (or the switch OFF). Keep the [wiring diagram](docs/wiring.png) open while you work.

1. **Test each motor on its own.** Briefly touch its two wires to the battery (3.7 V) and check it turns. Mark the terminal that makes the wheel roll **forward** when connected to `+`, for example with a red dot.
2. **Solder the 100 nF capacitors** across each motor's terminals (optional, but it reduces Wi-Fi interference).
3. **Mount the motors**: two on the left side, two on the right. The right-side motors face the opposite way from the left ones, which is normal.
4. **Wire the left side.** Connect both left motors in parallel so they roll the **same direction** for the same polarity: red-dot terminals together to **A01**, the other terminals together to **A02**.
5. **Wire the right side** the same way: red-dot terminals to **B01**, others to **B02**. If a side later turns the wrong way, swap its two wires at the driver, or change it in software (see [step 8](#8-first-power-up-and-testing)).
6. **Wire the battery** to the TP4056 `B+` / `B−`. Check the polarity! The wire colours on the battery connector can differ, so check the `+`/`−` marks on the battery.
7. **Wire TP4056 `OUT+` → switch → MT3608 `VIN+`**, and **`OUT−` → MT3608 `VIN−`**.
8. **Set the MT3608 to 5.0 V** with the multimeter, as described in [Setting the MT3608](#setting-the-mt3608-do-this-first). Don't skip this.
9. **Fit the 470–1000 µF capacitor** across MT3608 `VOUT+`/`VOUT−` (long leg or unmarked side = `+`).
10. **Wire 5 V**: MT3608 `VOUT+` → TB6612 `VM` and ESP32 `VIN`.
11. **Wire ground**: MT3608 `VOUT−` → TB6612 `GND` and ESP32 `GND`. Every part must share one ground.
12. **Wire logic**: ESP32 `3V3` → TB6612 `VCC`.
13. **Wire the 7 control lines** using the [pin mapping table](#esp32--tb6612fng).
14. (Optional) **Wire the battery divider** to GPIO34, with the small capacitor from GPIO34 to GND.
15. Check every connection again before turning the power on, especially **5 V and GND** to the ESP32 and the **battery polarity**.

---

## 7. Installing the software

### 7.1 Arduino IDE and the ESP32 board package

1. Install **Arduino IDE 2.x** from <https://www.arduino.cc/en/software>.
2. Open **File → Preferences** and add this to *Additional boards manager URLs*:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Open **Tools → Board → Boards Manager**, search **esp32**, and install **"esp32 by Espressif Systems"**. Versions 2.x and 3.x both work.
4. If the computer doesn't see the board, install the USB driver for the **CP2102** chip on the DevKit (Silicon Labs "CP210x VCP driver").

### 7.2 Upload the sketch

1. Open [`RC_Tamiya_CT32T/RC_Tamiya_CT32T.ino`](RC_Tamiya_CT32T/RC_Tamiya_CT32T.ino). Keep it inside its folder, because Arduino needs the folder and file names to match.
2. Choose:
   - **Tools → Board → esp32 → ESP32 Dev Module**
   - **Tools → Port →** the COM port that appears when you plug in the ESP32
   - Other options can stay at their defaults (Upload Speed 921600, Flash 4MB, Partition "Default 4MB with spiffs").
3. Click **Upload**. If it hangs at `Connecting....`, hold the **BOOT** button on the ESP32 until the upload starts.
4. Open **Tools → Serial Monitor** at **115200** baud. You should see:
   ```
   RC Tamiya CT 32 T starting...
   AP "RC Tamiya CT 32 T" at http://10.10.10.10
   ```

> 💡 You can upload over USB while the car's battery is connected. Lift the wheels off the table first.

No extra libraries are needed. The sketch uses `WiFi.h` and `WebServer.h`, which come with the ESP32 board package.

---

## 8. First power-up and testing

1. **Put the car on a box so the wheels are off the ground.**
2. Turn the switch ON. The **blue LED blinks**, meaning it is waiting for a phone.
3. On the phone, open Wi-Fi settings and join **`RC Tamiya CT 32 T`** (no password). The **blue LED stays on**.
   - **Android:** when it says *"This network has no internet access"*, choose **Stay connected**. Also **turn off mobile data**, or the phone may try to load the page over 4G/5G.
   - **iPhone:** if a "Log in" sheet pops up, close it and use Safari.
4. Open a browser and go to **`10.10.10.10`**. The top of the page shows **● connected**.
5. Push the stick gently **up**. **All four wheels** should roll **forward**.
6. Fix any wrong directions:

| What you see | Fix |
|---|---|
| Whole left side runs backward | Swap the wires on `A01`/`A02`, **or** set `LEFT_INVERT = true` |
| Whole right side runs backward | Swap the wires on `B01`/`B02`, **or** set `RIGHT_INVERT = true` |
| Front and rear on the **same side** fight each other | One motor on that side is wired the other way round: swap that motor's two wires |
| Pushing right turns the car **left** | Left and right are swapped: exchange the `A01/A02` pair with the `B01/B02` pair |

7. Test **right**: the left wheels go forward and the right wheels go backward. Test **left**: the opposite.
8. Put the car on the floor and drive.

---

## 9. Driving the car

### The control page

```
 ┌──────────────────────────────────────────────────────────────────────┐
 │                 ^              RC Tamiya CT 32 T  ● connected 🔋72% ⛶ │
 │          ┌─────────────┐      ┌─────┐ ┌───────────┬───────────┐       │
 │          │             │      │L  R │ │  Smooth   │   4-way   │       │
 │      <   │    (●)      │  >   │▮  ▮ │ │curves+spin│straight/  │       │
 │          │   stick     │      └─────┘ └───────────┴───────────┘       │
 │          └─────────────┘      Drive speed ━━━━━━━━━━━━━━━●━━━━  80%    │
 │                 v             Turn speed  ━━━━━━━━━●━━━━━━━━━  60%    │
 │                               ┌─────────────────────────────────┐    │
 │                               │       T U R B O  (hold)         │    │
 │                               └─────────────────────────────────┘    │
 └──────────────────────────────────────────────────────────────────────┘
```

| Control | What it does |
|---|---|
| **Analog stick** | Drag to drive. How far you push sets the speed. Let go and it springs back, and the car stops. There is a small dead zone in the centre. |
| **Arrows around the stick** | Light up orange for the direction you're pushing |
| **L / R bars** | Live command to the left and right motors: orange = forward, blue = reverse |
| **Smooth / 4-way** | Driving mode (see below). Remembered on the phone |
| **Drive speed** (20–100 %) | Top speed for forward/reverse. Remembered |
| **Turn speed** (20–100 %) | Top speed for spinning. Lower is easier to control. Remembered |
| **TURBO** (hold) | Full forward/reverse power (100 %), whatever the Drive speed slider says. The stick still sets how much of it you use. Spins aren't boosted. Let go to return to normal |
| **● connected / offline** | Green when the car answers, red when the link is lost |
| **🔋 %** | Battery level (only with the battery divider fitted) |
| **⛶** | Android Chrome only: full screen and landscape lock |

### Driving modes

- **Smooth** (default): the stick mixes throttle and steering. Up-right makes the left side faster than the right, so the car curves right. Pure left/right spins on the spot.
- **4-way**: the stick snaps to whichever direction you're pushing most, so the car goes straight or spins, never curves. This is closest to classic tank controls.

### Always landscape

- Hold the phone **sideways**: the page shows normally.
- Hold the phone **upright**, or with rotation lock on: the page is drawn turned 90°. **Turn the phone to the left** (top edge pointing left) and it reads as normal landscape.
- Turning the phone while driving stops the car, for safety.

### Keyboard (from a laptop connected to the car's Wi-Fi)

| Key | Action |
|---|---|
| ↑ / W | Forward |
| ↓ / S | Reverse |
| ← / A | Spin left |
| → / D | Spin right |
| Two keys together | Curve (Smooth mode) |
| Shift (hold) | Turbo |

### Getting more speed

From free to more work:

1. **Software (already in the sketch):** set **Drive speed** to 100 %, or hold **TURBO**. That's +25 % over the default 80 %.
2. **Raise the MT3608 output to 5.5–6.0 V** (6 V is the BO motors' maximum rating). That's about +10–20 %. Then start hard a few times: if the ESP32 resets (LED goes back to blinking), the MT3608 is at its limit, so go back to about 5.5 V. To check, measure TB6612 `VM` while driving on the floor. If it already sags well below 5 V, more voltage won't help.
3. **Faster BO motors** (for example a 300 RPM version instead of ~150–200 RPM) gives +50–100 %. **Bigger wheels** (85–100 mm) give +30–50 %. Both fit the same mounts and shafts but have less pulling power.
4. **2-cell LiPo (7.4 V) with a step-down converter** to 6 V for the motors and 5 V for the ESP32 removes the MT3608 limit. It needs a 2S charger/protection board instead of the TP4056.

> ⚠️ Don't run BO motors above 6 V: the plastic gears and brushes wear out quickly.

### Blue LED on the ESP32

| LED | Meaning |
|---|---|
| Blinking (0.5 s on / 0.5 s off) | Car is on, **no phone connected** |
| Steady on | A phone is **connected to the Wi-Fi** |
| Off | No power, or the sketch is not running |

---

## 10. Settings you can change

Everything is at the top of the sketch, in the **User settings** block.

| Setting | Default | Meaning |
|---|---|---|
| `AP_SSID` | `"RC Tamiya CT 32 T"` | Wi-Fi name |
| `AP_PASS` | `NULL` | `NULL` = open network. For a password, use something like `"mypassword"` (8+ characters) |
| `AP_IP` | `10.10.10.10` | Address of the control page |
| `AP_CHANNEL` | `6` | Wi-Fi channel (1–13). Change it if the area is crowded |
| `PIN_…` | see [Pin mapping](#5-pin-mapping) | GPIO assignment |
| `LEFT_INVERT` / `RIGHT_INVERT` | `false` | Reverse one side's direction without rewiring |
| `MIN_DUTY` | `70` | Lowest PWM (out of 255) that actually turns the motors. Raise it if the motors hum but don't move at low speed |
| `ACCEL_TIME_MS` | `500` | Time from standstill to full speed (the **start ramp**). Lower = punchier start but bigger current spike; don't go below about 400 |
| `DECEL_TIME_MS` | `250` | Time from full speed to stop, also used when reversing |
| `FAILSAFE_MS` | `600` | Stop if no command arrives for this long |
| `PWM_FREQ` | `20000` | Motor PWM frequency (20 kHz = silent) |
| `LED_BLINK_MS` | `500` | LED blink speed while waiting for a phone |
| `BATTERY_MONITOR` | `true` | Set to `false` if the 100 kΩ divider isn't fitted |
| `VBAT_CAL` | `1.00` | Voltage correction: multimeter reading ÷ page reading |
| `VBAT_REST_MS` | `3000` | Battery is only measured after the motors have been stopped this long |
| `VBAT_SMOOTH_S` | `20` | Averaging time of the battery voltage, in seconds |
| `VBAT_PCT_STEP` | `5` | Battery % is shown in steps of this size |
| `VBAT_RISE_PCT` | `10` | Shown % only goes back up after rising this much (charging) |

On the web page (inside the sketch's `INDEX_HTML`):

| Setting | Default | Meaning |
|---|---|---|
| `DEADZONE` | `0.12` | Centre area of the stick that is ignored (12 %) |
| Drive / Turn slider `value` | `80` / `60` | Starting slider positions (before the phone remembers your own) |

---

## 11. Troubleshooting

| Problem | Likely cause and fix |
|---|---|
| Can't find the Wi-Fi network | Sketch not running: check the Serial Monitor. Check the ESP32 gets 5 V on `VIN`. |
| Joined the Wi-Fi but the page won't load | Type `http://10.10.10.10` (with `http://`). **Android:** turn off mobile data and choose "stay connected". |
| Page shows **offline** | You left the car's Wi-Fi, or the car reset. Reload the page. |
| **ESP32 resets** when the motors start (LED starts blinking again, Wi-Fi drops) | The 5 V rail sags. Fit or enlarge the 470–1000 µF capacitor at the MT3608 output, use shorter and thicker power wires, increase `ACCEL_TIME_MS`, and check the battery is charged. |
| Motors hum but don't turn at low stick | Raise `MIN_DUTY` (try 90–110). |
| One side runs backward | See the table in [step 8](#8-first-power-up-and-testing) (`LEFT_INVERT` / `RIGHT_INVERT`). |
| Car turns the wrong way | Left and right motor pairs are swapped at the driver. |
| Car pulls to one side when going straight | Normal for cheap BO motors. Try swapping wheels/motors, or lower the speed. |
| Battery shows **n/a** or **0 %** | The 100 kΩ divider isn't fitted (set `BATTERY_MONITOR = false`), or it's wired wrong. |
| Battery % doesn't change while driving | Expected: it's measured only when the car has stood still for 3 s, so motor load doesn't distort it. |
| Battery % differs from the real charge | Compare the page's voltage with a multimeter at TP4056 `OUT+` and set `VBAT_CAL`. Fit the D34 capacitor. |
| Everything cuts out under hard driving | The TP4056 protection tripped from too much current (stalled wheels). Switch off and on again. Avoid pushing against walls. |
| TB6612 gets hot | Wheels stalled or blocked. Each channel carries two motors. Keep the wheels free and lower **Drive speed**. |
| Upload fails (`Connecting...` timeout) | Hold **BOOT** during upload. Try another USB cable (some are charge-only). Install the CP2102 driver. |
| Compile error about `ledcSetup` / `ledcAttach` | Update the ESP32 board package. The sketch supports both 2.x and 3.x, so a very old core (1.x) may be the cause. |

---

## 12. Safety notes

- **LiPo batteries can catch fire** if punctured, crushed, short-circuited or over-discharged. Mount the battery where a crash can't hit it, and never use a swollen battery.
- **Always keep the TP4056 protection in the circuit.** Never connect the motors or the MT3608 directly to the battery.
- **Set the MT3608 to 5.0 V before** connecting the ESP32.
- **Turn the car off while charging**, and don't leave it charging unattended.
- The Wi-Fi is **open by default**: anyone nearby can join and drive the car. If that matters, set `AP_PASS` (8+ characters).
- Lift the wheels off the ground when testing on the bench.

---

## 13. Project files

```
Tamiya-CT-32T/
├── README.md                     ← this file
├── RC_Tamiya_CT32T/
│   └── RC_Tamiya_CT32T.ino       ← the sketch (web page included inside it)
├── assets/
│   ├── car.jpg                   ← photo of the finished car (from image.HEIC)
│   ├── demo.mp4                  ← driving video, 720p H.264 (from video.MOV)
│   └── demo-preview.gif          ← 6-second animated preview shown in this README
├── docs/
│   ├── wiring.svg                ← wiring diagram (shown in this README)
│   └── wiring.png                ← same diagram as a high-resolution image
├── preview/
│   └── stick_preview.html        ← standalone copy of the control page, for design previews
├── eps32-wroom-32.png            ← ESP32 DevKit pinout
├── TB6612FNG.jpg                 ← motor driver
├── BO Gear Motor 4 Pcs.jpg       ← motors and wheels
├── 606090 battery.jpg            ← LiPo battery
├── TP-4056.png                   ← charger / protection module
└── MT3608.jpg                    ← boost converter
```

> The web page is stored inside the `.ino` as `INDEX_HTML`. `preview/stick_preview.html` is a copy used for design previews. If you edit the page, edit it in the `.ino`, because that is what the car serves.
