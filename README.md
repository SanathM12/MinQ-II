# MinQ-II

**A 4-qubit photonic demonstrator that runs the Bernstein–Vazirani algorithm with lasers, waveplates and servos.**

You pick a secret 4-bit string. MinQ-II hides it inside an optical "black box," fires four lasers through it once, and reads your secret back off four light sensors. One query, all four bits.

MinQ-II shows quantum-style interference in polarized light. It does **not** claim a quantum speedup: each laser beam is a classical, independent stand-in for one qubit. The goal is to make the structure of the algorithm (Hadamard → oracle → Hadamard → measure) visible and hands-on.

---

## Contents

1. [The Bernstein–Vazirani algorithm](#1-the-bernsteinvazirani-algorithm)
2. [How MinQ-II implements it](#2-how-minq-ii-implements-it)
3. [Using MinQ-II](#3-using-minq-ii)
4. [Software structure](#4-software-structure)
5. [PCB and hardware design](#5-pcb-and-hardware-design)
6. [Building and flashing](#6-building-and-flashing)
7. [Diagnostic modes](#7-diagnostic-modes)
8. [Repository layout](#8-repository-layout)

---

## 1. The Bernstein–Vazirani algorithm

### The problem

A black box (oracle) hides an *n*-bit secret string **s**. Given any input **x**, it returns one bit:

```
f(x) = s · x  (mod 2) = s₀x₀ ⊕ s₁x₁ ⊕ … ⊕ sₙ₋₁xₙ₋₁
```

**Classically**, each query reveals at most one bit of **s**. The usual approach queries with x = 0001, 0010, 0100, 1000, so finding an *n*-bit secret takes **n queries**.

**Quantum mechanically**, Bernstein–Vazirani recovers all of **s** with **one query**.

### The circuit

```
|0⟩ ─ H ─┤        ├─ H ─ measure → s₀
|0⟩ ─ H ─┤ oracle ├─ H ─ measure → s₁
|0⟩ ─ H ─┤  U_f   ├─ H ─ measure → s₂
|0⟩ ─ H ─┤        ├─ H ─ measure → s₃
```

1. **Hadamard.** Each qubit starts in |0⟩. A Hadamard gate puts it into the equal superposition (|0⟩ + |1⟩)/√2, so the register holds all 2ⁿ inputs at once.
2. **Oracle (phase kickback).** The oracle applies the phase (−1)^(s·x) to each basis state |x⟩. Because s·x is a sum of independent terms, this splits into one gate per qubit:
   ```
   U_f = Z^s₀ ⊗ Z^s₁ ⊗ Z^s₂ ⊗ Z^s₃
   ```
   In words, **apply a Pauli-Z gate to qubit i exactly when sᵢ = 1**. Qubits where sᵢ = 0 are left alone.
3. **Hadamard again.** The phase pattern now interferes. For each qubit:
   - sᵢ = 0: H · I · H = I, so the qubit returns to **|0⟩**.
   - sᵢ = 1: H · Z · H = X, so the qubit flips to **|1⟩**.
4. **Measure.** The register now reads exactly **s**, deterministically, from a single pass through the oracle.

The key identity behind MinQ-II is **HZH = X**. A phase flip between two Hadamards becomes a bit flip you can measure.

---

## 2. How MinQ-II implements it

Each of the four qubits is a laser beam, and its state is the beam's **polarization**:

| Quantum concept | MinQ-II optical element |
|---|---|
| Qubit initialized to \|0⟩ | Laser diode followed by an input polarizer |
| Hadamard gate (H) | Fixed waveplate that rotates the polarization into a diagonal basis |
| Oracle bit sᵢ (Pauli-Z) | Waveplate on a **servo arm**: lowered into the beam when sᵢ = 1, raised out of it when sᵢ = 0 |
| Second Hadamard (H) | Second fixed waveplate |
| Measurement | Output polarizer plus a light sensor (photodetector in a 100 kΩ divider) |

Each channel is an **H – Z – H** optical path with polarizers at both ends:

```
 LASER ─▶ [Polarizer] ─▶ [H] ─▶ [Z on servo] ─▶ [H] ─▶ [Polarizer] ─▶ SENSOR ─▶ 74HC4051 ─▶ ADC
```

- **Z absent (sᵢ = 0):** H·H = I. The polarization comes back unchanged, the output polarizer blocks it, and the sensor reads **LOW → 0**.
- **Z present (sᵢ = 1):** H·Z·H = X. The polarization is flipped, the light passes the output polarizer, and the sensor reads **HIGH → 1**.

The four servos together form the oracle, and their positions *are* the secret. Turning on the lasers is the single query. The four sensors are then read through an analog multiplexer, and each reading is compared against a threshold to recover **s**.

---

## 3. Using MinQ-II

### Powering on

Plug in a USB-C Power Delivery source. The onboard PD trigger, buck converter and LDO produce the 5 V and 3.3 V rails. On boot:

- All four servos stagger down to their starting position (all bits = 0).
- The lasers stay **off** until a measurement.
- The heartbeat LED on PA26 blinks at 1 Hz to show the firmware is running.

### Playing a round

| Step | What you do | What MinQ-II shows |
|---|---|---|
| 1 | Look at the entry screen | *"Enter your secret bitstring code"* with `0 0 0 0` above labels **B0–B3** |
| 2 | **Tap** a button (B0–B3) | The matching bit toggles on screen, and that qubit's servo moves its Z waveplate in or out of the beam |
| 3 | Repeat until the screen shows your secret | Any of the 16 values `0000`–`1111` |
| 4 | **Hold any button for about 1 second** | *"secret encoded in black box."* then *"turning lasers on..."* |
| 5 | Wait | The lasers fire, and your secret is shown at the top for comparison |
| 6 | Press any button | MinQ-II shows `B0 reads HIGH/LOW` … `B3 reads HIGH/LOW` |
| 7 | Watch | *"MinQ guesses your secret is:"* followed by the measured bitstring |
| 8 | Check the verdict | **"MinQ wins!"** if the measurement matches your secret, **"You win"** if it doesn't |
| 9 | Press any button to restart | The lasers turn off, the raised waveplates return one at a time, and the bits reset to `0000` |

### Button behavior

- **Tap** (press and release in under 1 s): toggles one bit. The toggle happens on *release*, so a long press never also flips a bit.
- **Hold** (at least 1 s): submits the secret and starts the measurement.
- All buttons are debounced for 30 ms. Buttons held during startup are ignored until released.
- "Press any button" prompts wait for a clean release and then a new press, so one long press can't skip two screens.

### Tips

- Ambient light adds to every sensor reading. Keep the enclosure closed during a measurement.
- If the screen shows **"ADC timeout"**, the ADC stopped responding. Power cycle and run the [ADC test mode](#7-diagnostic-modes).
- If one bit is always wrong, use the ADC test mode to check that channel's HIGH/LOW readings against the 3500-count threshold, and the servo endpoints for that waveplate.

---

## 4. Software structure

The firmware is bare-metal C for the **TI MSPM0G3507** (Arm Cortex-M0+, 80 MHz from a 16 MHz crystal) in its 32-pin VSSOP package. It is built with TI Code Composer Studio and the TI Arm Clang compiler, and uses register-level access plus TI DriverLib for the timers.

### Modules (`sw/src`)

| File | Responsibility |
|---|---|
| [`main.c`](sw/src/main.c) | Picks the application at compile time with `APP_MODE`: the demo or one of three diagnostics |
| [`demo.c`](sw/src/demo.c) / `.h` | The Bernstein–Vazirani game: secret entry screen, oracle encoding, laser capture, readout, verdict and restart |
| [`buttons.c`](sw/src/buttons.c) / `.h` | Four-button debouncing, tap vs. hold detection, and the "press any button" helper |
| [`servos.c`](sw/src/servos.c) / `.h` | Hardware PWM for the four servos (50 Hz, 500–2500 µs pulses) and the qubit-to-motor mapping |
| [`sensors.c`](sw/src/sensors.c) / `.h` | ADC0 setup, 74HC4051 channel select, 8-sample averaging, and the photodetector-to-qubit mapping |
| [`board.c`](sw/src/board.c) / `.h` | Port A power-up, GPIO/IOMUX setup, laser gate, 500 ms heartbeat timer, LCD timer shutdown |
| [`diagnostics.c`](sw/src/diagnostics.c) / `.h` | Bring-up and test programs: heartbeat, LCD, mux and ADC/servo/laser |

Shared drivers in [`sw/inc`](sw/inc) supply the clock (`Clock.c`), the ST7735 LCD over SPI1 (`ST7735.c`, `SPI.c`) and the timers (`Timer.c`).

### Call graph (demo mode)

```
main
└── Demo_Run
    ├── ActivatePortA, BoardIO_Init          (laser gate held low first)
    ├── Clock_Init_HFXT_16_80MHz, SysTick_Init
    ├── Sensor_Init                          (ADC0 channel 7 on PA22)
    ├── Servos_Init                          (TIMA0 and TIMA1 PWM)
    ├── ST7735_InitR, Stop_LCD_Timer
    ├── Heartbeat_Start ──▶ TIMG12_IRQHandler (toggles PA26 every 500 ms)
    └── loop every 10 ms
        ├── Buttons_Poll
        ├── tap  ──▶ Demo_Servo_Set ──▶ Servo_Set   (oracle encoding)
        └── hold ──▶ Capture
                     ├── laser gate ON (PA12)
                     ├── Sensor_Sweep ──▶ Sensor_ReadAverage ──▶ Mux_Select, Sensor_Read
                     ├── threshold readings ──▶ guess
                     └── display guess, compare to secret
```

### Data flow

```
Buttons (PA0, PA1, PA3, PA4)
   │ debounced taps
   ▼
secret bits ──▶ Demo_Servo_Set ──▶ PWM (PA8–PA11) ──▶ servos ──▶ Z waveplates (oracle)
                                                                   │
                                     laser gate (PA12) ──▶ lasers ─┘ through H-Z-H optics
                                                                   ▼
                                                       4 photodetectors
                                                                   │
                                      74HC4051 select (PA14, PA15) ┘
                                                                   ▼
                                       ADC0 CH7 (PA22), 12 bit, 8× average
                                                                   │
                                      ≥ 3500 counts → 1, else 0    ▼
                                                     guess ──▶ ST7735 LCD (SPI1)
```

### Design details

- **Servo PWM.** TIMA0 (CC0, CC1) and TIMA1 (CC0, CC1) are clocked at 1 MHz (80 MHz ÷ 8 ÷ 10) with a 20 ms period. A pulse of 500 µs means "down" and 2500 µs means "up", for 180° of travel. Compare updates are shadowed to the zero event, so a pulse is never cut mid-period. At startup the outputs are connected one at a time, 200 ms apart, to limit inrush current on the 5 V rail.
- **Hardware remapping in software.** The PCB swaps the MOTOR2 and MOTOR3 net names, and the sensors are routed in reverse order (PHOTO1–4 → Q3–Q0). Two lookup tables handle this: `Motor_By_Qubit[] = {2, 1, 0, 3}` and `Photo_To_Qubit(p) = 3 − p`. `DEMO_SERVO_REVERSED_MASK` flips the direction of one servo that was mounted mirrored. The rest of the firmware works only in logical qubit order.
- **ADC.** 12-bit single conversions on channel 7 against the VDDA reference, with a long sample window (`SCOMP0 = 320`) because of the 100 kΩ divider and the mux's on-resistance. Every read has a timeout, so a stalled ADC shows up on screen instead of hanging the program.
- **Mux settling.** `Mux_Select` drives S1:S0, then waits 10 ms before sampling. The diagnostics read the select pins back on PA14/PA15 to check them.
- **Laser safety.** `BoardIO_Init` drives the laser gate low *before* the clock and LCD start, so the lasers never glitch on during boot. They are on only during a capture and are turned off on restart.
- **Timing.** The demo polls every 10 ms. The only interrupt is the 500 ms heartbeat (about 0.5 µs per call). The LCD library's SD-card timer (TIMG0) is disabled because the display is driven by polling. A full capture, including the display updates, takes about 600 ms.

---

## 5. PCB and hardware design

The custom two-layer board was designed in **KiCad**. It lives in [`hw/ECE445L_Lab7`](hw/ECE445L_Lab7) as a hierarchical schematic with one sheet per subsystem. Fabrication outputs (Gerbers, drill files and IPC netlist) are in [`production/`](hw/ECE445L_Lab7/production).

### Schematic sheets

| Sheet | Contents |
|---|---|
| `Lab7_power.kicad_sch` | USB-C Power Delivery trigger board (U7) → MINI560 buck converter (U3) → **+5 V** rail for servos and lasers; LP2950-3.3 LDO (U5) → **+3.3 V** rail for logic; bulk and decoupling capacitors; test points |
| `Lab7_microcontroller.kicad_sch` | MSPM0G3507 (32-pin VSSOP), 16 MHz crystal (Y1) with 10 pF load capacitors, reset switch, SWD debug header (J4), heartbeat and status LEDs, decoupling |
| `Lab7_Input.kicad_sch` | Four tactile buttons with 10 kΩ pull-downs; four photodetector headers (PHOTO1–4) with 100 kΩ divider resistors; **74HC4051** 8:1 analog mux (U1) feeding one ADC pin |
| `Lab7_Output.kicad_sch` | Adafruit ST7735R 1.8" TFT (U2) on SPI1; four 3-pin servo headers (MOTOR1–4) with 100 µF local bulk capacitors; four laser headers (LASER1–4) with 51 Ω current-limiting resistors, all switched by one **2N7000** low-side MOSFET (Q1) |

### Pin map (MSPM0G3507, Port A only)

| Pin | Function | Connected to |
|---|---|---|
| PA0, PA1, PA3, PA4 | GPIO in (pull-down) | Buttons B0–B3 |
| PA5 / PA6 | HFXIN / HFXOUT | 16 MHz crystal |
| PA8 | TIMA0_C0 PWM | MOTOR1 |
| PA9 | TIMA0_C1 PWM | MOTOR3 connector |
| PA10 | TIMA1_C0 PWM | MOTOR2 connector |
| PA11 | TIMA1_C1 PWM | MOTOR4 |
| PA12 | GPIO out | Laser gate (2N7000) |
| PA13 | GPIO out | LCD D/C |
| PA14, PA15 | GPIO out, read back | 74HC4051 S0, S1 |
| PA16 / PA17 / PA18 | SPI1 POCI / SCLK / PICO | ST7735 LCD |
| PA22 | ADC0 CH7 | 74HC4051 common output |
| PA24 | GPIO out | LCD RESET |
| PA25 | GPIO out | LCD SD-card CS |
| PA26 | GPIO out | Heartbeat LED |
| PA27 | GPIO out | LCD TFT_CS |

### Power budget (measured)

| System state | +3.3 V rail | +5 V rail |
|---|---|---|
| Idle | 46 mA | 91 mA |
| Optical capture (lasers on) | 128 mA | 173 mA |
| One servo moving | 46 mA | 581 mA |
| Peak, everything on | 161 mA | 2,165 mA |

The servos account for most of the peak current. That is why the board uses USB-PD with a buck converter on the 5 V rail, and why servo startup and return are staggered in firmware.

### Measured performance

- **Optical SNR:** about **42 dB** (20·log₁₀(|μ₁ − μ₀| / σ)) across all four channels, from 8-sample averaged readings. That leaves plenty of margin around the HIGH/LOW threshold.
- **CPU load:** the heartbeat ISR uses about 0.0001% of the CPU; a button poll takes about 3 µs.

### Enclosure

The 3D-printed enclosure holds the board, LCD, buttons, the four laser/waveplate/sensor optical channels and the servo mounts:

- [`ECE445LFinalProject.step`](ECE445LFinalProject.step): editable CAD
- [`ECE445LFinalProject.stl`](ECE445LFinalProject.stl): mesh for slicing
- [`MinQ.3mf`](MinQ.3mf): print-ready slicer project

The bill of materials is in [`Lab7BOM.xlsx`](Lab7BOM.xlsx), and component datasheets are indexed in [`Datasheets.xlsx`](Datasheets.xlsx).

---

## 6. Building and flashing

**Requirements:** TI Code Composer Studio (Theia) with the MSPM0 SDK and the TI Arm Clang toolchain, plus an XDS110 (or compatible) SWD debug probe.

1. In CCS, choose **File → Import Project(s)** and select `sw/src`.
2. Build the **Debug** configuration.
3. Connect the probe to the **J4** SWD header and power the board over USB-C.
4. Flash and run. The target configuration is in `sw/src/targetConfigs`.

To build a diagnostic instead of the demo, define `APP_MODE` in the project's predefined symbols (for example `APP_MODE=3`), or change the default in [`main.c`](sw/src/main.c).

---

## 7. Diagnostic modes

| `APP_MODE` | Mode | What it does |
|---|---|---|
| `0` *(default)* | **Demo** | The full Bernstein–Vazirani game |
| `1` | **Mux test** | Buttons B1–B4 choose a photodetector channel. Shows the selected channel, the S1:S0 levels read back from the pins, and the raw ADC value. Lasers stay off. |
| `2` | **LCD test** | Draws RGB color bars and a line, and counts up every 500 ms, to check SPI1 and the display |
| `3` | **ADC / servo / laser test** | Shows live averaged readings for all four sensors with their qubit mapping. Tap B0–B3 to move each servo (in physical connector order); hold to toggle the lasers. Use this to calibrate the threshold and servo endpoints. |

`main0()` in `diagnostics.c` is a standalone heartbeat-only program for first power-up of a new board. It checks the crystal, clock and PA26 LED.

---

## 8. Repository layout

```
.
├── sw/
│   ├── src/            MinQ-II firmware (CCS project)
│   ├── inc/            Shared MSPM0 drivers (clock, LCD, SPI, timers, …)
│   └── lib/            Supporting libraries
├── hw/
│   └── ECE445L_Lab7/   MinQ-II KiCad schematic, PCB and production files
├── 74HC4051/           Mux symbol, footprint and 3D model
├── USB-Receptacle_Port/ USB connector symbol, footprint and 3D model
├── *.step / *.stl / MinQ.3mf   Enclosure CAD
├── Lab7BOM.xlsx        Bill of materials
└── Datasheets.xlsx     Component datasheet index
```
