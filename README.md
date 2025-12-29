# EC200U IoT Core

A robust, asynchronous **Finite State Machine (FSM)** communication core for the
**Quectel EC200U-EU** modem, implemented using the Win32 Serial API.

This project provides an industrial-grade foundation for AT command
orchestration, modem bring-up, and URC handling, designed to operate reliably
under real-world serial latency and timing constraints.

---

## Overview
The EC200U IoT Core establishes a clean and deterministic communication layer
between host software and the EC200U modem.

Instead of relying on fragile delay-based logic, this core uses **flag-driven
synchronization and mailbox signaling** to guarantee command–response integrity
without blocking execution.

---

## Key Technical Features
- **Deterministic FSM Architecture**  
  Manages modem lifecycle states (Initialization, Power Check, Configuration,
  Idle, Recovery) with predictable behavior.

- **Command “Sent” Flag Logic**  
  Ensures each AT command is transmitted exactly once per state, eliminating
  common *missing-command* and double-send issues caused by serial latency.

- **Mailbox-Based Synchronization**  
  Decouples the URC parser from FSM control using status flags
  (`mail_ok`, `mail_error`, `mail_rdy`).

- **Ring-Buffered Serial I/O**  
  Implements a 32 KB circular buffer to safely absorb high-volume URC traffic
  without data loss.

- **Simulation Support**  
  Includes a simulation state for RSSI and GPS data to validate system behavior
  before enabling live hardware features.

---

## USB AT Port Verification (Important)
Because USB-to-serial enumeration may differ between systems, **the user must
verify the correct USB AT port on their own laptop or PC** before running the
application.

The COM port number used on the developer’s system may not match the one
assigned on another machine.

### Recommended Checks
- Open **Windows Device Manager**
- Expand **Ports (COM & LPT)**
- Identify the **Quectel USB AT Port** associated with the EC200U modem
- Update the COM port setting in `main.c` to match the detected port

Failure to select the correct AT port will prevent the modem from responding to
AT commands.

---

## Verified Execution Flow
```text
[SYS] Booting EC200U Industrial IoT Core
[TX] AT
[RX] OK
[SYS] Modem online
[TX] ATE0
[RX] OK
[TX] AT+CMEE=2
[RX] OK
[SIM] {"rssi":99,"gps":[0.0000,0.0000]}
```

---

## Project Structure
```text
src/    Core source code (FSM, serial HAL, URC parser)
bin/    Precompiled executable for validation and testing
docs/   (Planned) Architecture and protocol documentation
```

---

## Setup & Compilation

### Requirements
- Windows OS
- MinGW (GCC) or Visual Studio toolchain
- Quectel EC200U-EU modem connected via USB

### Compile (MinGW)
```bash
gcc src/main.c -o bin/ec200u_iot_core.exe
```

### Run
Ensure the modem is connected to the **verified USB AT COM port**
(default example: `COM11`, configurable in `main.c`).

---

## Contributors
- **Mehdi Amiri** — Lead Developer  
- **Faridi** ([@Faridi1419](https://github.com/Faridi1419))  
- **ElectronDriven** ([@ElectronDriven](https://github.com/ElectronDriven))

---

## License
License to be defined (MIT recommended).

