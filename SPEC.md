# UHPEngine Technical Specification

**Version:** 1.0.0  
**Last Updated:** 2026-03-31

---

## Table of Contents

1. [Overview](#overview)
2. [Hardware Architecture](#hardware-architecture)
3. [Microcontroller Specifications](#microcontroller-specifications)
4. [Pin Matrix](#pin-matrix)
5. [Power System](#power-system)
6. [Parallel Bus Protocol](#parallel-bus-protocol)
7. [Command Protocol](#command-protocol)
8. [Safety System](#safety-system)
9. [Protocol Handlers](#protocol-handlers)
10. [Memory Map](#memory-map)
11. [Boot Sequence](#boot-sequence)
12. [Recovery Modes](#recovery-modes)
13. [Chip Database](#chip-database)

---

## Overview

UHPEngine (Universal Hardware Programmer Engine) is an open-source hardware programmer designed with:

- **Maximum Versatility**: Support for SPI, I2C, JTAG, SWD, UART, and 1-Wire
- **Maximum Safety**: Hardware protection, pre-op checks, real-time monitoring
- **Maximum Accessibility**: Web UI, CLI, Python API, WiFi connectivity

---

## Hardware Architecture

### Block Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                         UHPEngine Board                          │
│                                                                  │
│  ┌──────────────┐         ┌──────────────┐                     │
│  │   ESP32-S3   │ 8-bit   │   RP2350A    │                     │
│  │   (Master)   │◄───────►│(PIO Engine)  │                     │
│  │              │ Parallel │              │                     │
│  │ • WiFi       │  Bus    │ • 12 PIO SMs │                     │
│  │ • Web Server │ 20-40MHz│ • Real-time  │                     │
│  │ • Safety     │         │   Protocol   │                     │
│  └──────┬───────┘         └──────┬───────┘                     │
│         │                          │                              │
│         │ USB-C                    │ USB-C                        │
│         ▼                          ▼                              │
│   [Device Mode]            [Picoprobe Mode]                      │
│                                                                  │
│  ┌───────────────────────────────────────────────────────────┐  │
│  │                    Pin Matrix (16 pins)                     │  │
│  │  JP1  JP2  JP3  JP4  JP5  JP6  JP7  JP8  JP9  JP10 ...   │  │
│  │   │    │    │    │    │    │    │    │    │    │         │  │
│  │   ▼    ▼    ▼    ▼    ▼    ▼    ▼    ▼    ▼    ▼         │  │
│  │ TXS0108E (Bidirectional Level Shifters x2)                │  │
│  └───────────────────────────────────────────────────────────┘  │
│                            │                                     │
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────┐            │
│  │  MC34063    │  │  MC34063    │  │   INA219    │            │
│  │  VCC Power  │  │  VPP Gen    │  │  Current    │            │
│  │  1.2-5.0V   │  │  12V        │  │  Monitor    │            │
│  └─────────────┘  └─────────────┘  └─────────────┘            │
└─────────────────────────────────────────────────────────────────┘
```

### Component List

| Component | Part Number | Quantity | Purpose |
|-----------|-------------|----------|---------|
| Master MCU | ESP32-S3-WROOM-1U | 1 | Web server, WiFi, safety, protocols |
| PIO Engine | RP2350A | 1 | Real-time pin control, PIO state machines |
| Level Shifter | TXS0108E | 2 | Bidirectional 1.4V-5.5V level translation |
| VCC Regulator | MC34063 | 1 | Programmable VCC (1.2V-5.0V) |
| VPP Generator | MC34063 + Charge Pump | 1 | 12V for EPROM |
| Current Monitor | INA219 | 1 | Real-time current sensing (0.1Ω shunt) |
| Voltage Supervisor | MCP1792 | 1 | OVP/UVP protection |

---

## Microcontroller Specifications

### ESP32-S3 (Master Controller)

| Parameter | Value |
|-----------|-------|
| **Model** | ESP32-S3-WROOM-1U |
| **CPU** | Xtensa LX7 dual-core @ 240MHz |
| **SRAM** | 512KB |
| **Flash** | 8MB (external) |
| **PSRAM** | 8MB (optional) |
| **Connectivity** | WiFi 802.11 b/g/n, Bluetooth 5.0 |
| **USB** | USB 2.0 OTG |
| **GPIO** | 44 available |
| **I2C** | 2 channels |
| **SPI** | 4 channels |
| **UART** | 3 channels |

### RP2350A (PIO Engine)

| Parameter | Value |
|-----------|-------|
| **Architecture** | Dual ARM Cortex-M33 + RISC-V |
| **Clock** | Up to 150MHz |
| **PIO State Machines** | 12 (6 per PIO block) |
| **SRAM** | 520KB |
| **Flash** | QSPI up to 16MB |
| **USB** | USB 1.1 device (with Picoprobe) |
| **GPIO** | 48 (via GPIO matrix) |

---

## Pin Matrix

### Pin Capabilities

Each of the 16 pins (JP1-JP16) can be independently configured as:

| Mode | Description | Use Case |
|------|-------------|----------|
| **HI-Z** | High impedance input | Disconnected/protected |
| **VCC** | Programmable voltage output | Power target chip |
| **VPP** | 12V programming voltage | EPROM, flash programming |
| **GND** | Ground reference | Ground connections |
| **DATA** | Bidirectional data | Via TXS0108E level shifter |
| **PULL-UP** | Connected to VCC via 10K | I2C pull-ups, weak high |
| **PULL-DOWN** | Connected to GND via 10K | Weak ground |

### Pin Assignment (Default)

| Pin | Default Function | Notes |
|-----|-----------------|-------|
| JP1 | SPI: CS | Configurable |
| JP2 | SPI: MOSI | Via TXS0108E |
| JP3 | SPI: MISO | Via TXS0108E |
| JP4 | SPI: SCK | Configurable |
| JP5 | I2C: SDA | Via TXS0108E |
| JP6 | I2C: SCL | Via TXS0108E |
| JP7 | JTAG: TDI | Configurable |
| JP8 | JTAG: TDO | Configurable |
| JP9 | JTAG: TCK | Configurable |
| JP10 | JTAG: TMS | Configurable |
| JP11-JP16 | GPIO/Expansion | Free for custom protocols |

### Pin Mode Configuration

```c
typedef enum {
    PIN_MODE_HIZ          = 0,    // High impedance
    PIN_MODE_VCC          = 1,    // Power output
    PIN_MODE_VPP          = 2,    // Programming voltage
    PIN_MODE_GND          = 3,    // Ground
    PIN_MODE_DATA_OUT     = 4,    // Push-pull output
    PIN_MODE_DATA_IN      = 5,    // Input
    PIN_MODE_PULL_UP      = 6,    // 10K to VCC
    PIN_MODE_PULL_DOWN    = 7,    // 10K to GND
} uhpe_pin_mode_t;
```

---

## Power System

### VCC Regulation

| Parameter | Value |
|-----------|-------|
| **Voltage Range** | 1.2V - 5.0V |
| **Max Current** | 500mA |
| **Regulation** | MC34063 buck converter |
| **Resolution** | 100mV |
| **Accuracy** | ±5% |

### VPP Generation

| Parameter | Value |
|-----------|-------|
| **Voltage** | 12V ±5% |
| **Max Current** | 30mA |
| **Generation** | MC34063 boost + charge pump |
| **Use** | EPROM programming, flash VPP |

### Voltage Presets

| Name | Voltage | Common Use |
|------|---------|------------|
| 1V2 | 1.2V | Low voltage logic |
| 1V8 | 1.8V | Some NAND flash |
| 2V5 | 2.5V | Legacy devices |
| 3V3 | 3.3V | Most common (MCU, flash) |
| 5V0 | 5.0V | Legacy TTL, some EEPROM |

---

## Parallel Bus Protocol

### Electrical Interface

```
ESP32-S3                          RP2350
   │                                 │
   │  D0 ───────────────────────── D0 │
   │  D1 ───────────────────────── D1 │
   │  D2 ───────────────────────── D2 │
   │  D3 ───────────────────────── D3 │
   │  D4 ───────────────────────── D4 │
   │  D5 ───────────────────────── D5 │
   │  D6 ───────────────────────── D6 │
   │  D7 ───────────────────────── D7 │
   │                                 │
   │  /WR ──────────────────────── /WR │
   │  /RD ──────────────────────── /RD │
   │  /CS ──────────────────────── /CS │
   │  INT ──────────────────────── INT │
   │  RST ──────────────────────── RST │
```

### Bus Timing

| Parameter | Min | Max | Unit |
|-----------|-----|-----|------|
| Clock Frequency | 20 | 40 | MHz |
| Setup Time (DS) | 5 | - | ns |
| Hold Time (DH) | 3 | - | ns |
| /CS Low to /WR | 10 | - | ns |
| /WR Pulse Width | 25 | - | ns |

### Register Map

| Address | Register | R/W | Description |
|---------|----------|-----|-------------|
| 0x00 | CMD | W | Command register |
| 0x01 | STATUS | R | Status flags |
| 0x02 | PARAM1 | R/W | Parameter 1 |
| 0x03 | PARAM2 | R/W | Parameter 2 |
| 0x04 | LENGTH | R/W | Data length |
| 0x05 | ADDRESS | R/W | Target address |
| 0x06 | FLAGS | R/W | Control flags |
| 0x07 | VERSION | R | Firmware version |
| 0x100+ | DATA | R/W | Data buffer |

---

## Command Protocol

### Command Packet Format

```c
typedef struct {
    uint8_t     cmd;        // Command opcode
    uint8_t     pin_start;  // Start pin index
    uint8_t     pin_count;   // Number of pins
    uint8_t     flags;       // Command flags
    uint32_t    param1;     // Protocol-specific param 1
    uint32_t    param2;     // Protocol-specific param 2
    uint32_t    length;      // Data length
    uint32_t    address;     // Target address
} uhpe_cmd_packet_t;
```

### Command Opcodes

| Opcode | Name | Description |
|--------|------|-------------|
| 0x00 | CMD_NOP | No operation |
| 0x01 | CMD_SET_PIN_MODE | Set pin mode(s) |
| 0x02 | CMD_SET_ALL_PINS | Set all pins at once |
| 0x10 | CMD_SPI_TRANSFER | SPI data transfer |
| 0x11 | CMD_I2C_TRANSFER | I2C data transfer |
| 0x12 | CMD_JTAG_SHIFT | JTAG shift operation |
| 0x13 | CMD_SWD_TRANSFER | SWD transfer |
| 0x14 | CMD_UART_TX | UART transmit |
| 0x20 | CMD_GPIO_READ | Read GPIO pins |
| 0x21 | CMD_GPIO_WRITE | Write GPIO pins |
| 0x30 | CMD_DELAY_US | Microsecond delay |
| 0x31 | CMD_DELAY_MS | Millisecond delay |
| 0x40 | CMD_STREAM_START | Start streaming mode |
| 0x41 | CMD_STREAM_STOP | Stop streaming mode |
| 0xF0 | CMD_GET_STATUS | Get system status |
| 0xFF | CMD_RESET | Reset RP2350 |

### Response Packet Format

```c
typedef struct {
    uint8_t     status;        // Status code
    uint8_t     flags;         // Response flags
    uint16_t    reserved;       // Reserved
    uint32_t    bytes_rcvd;     // Bytes received
    uint32_t    timestamp;      // Timestamp
    uint32_t    error_code;     // Error code if any
} uhpe_rsp_packet_t;
```

---

## Safety System

### Protection Mechanisms

1. **Overcurrent Protection**
   - Hardware limit: 600mA
   - Response time: <1µs
   - Action: Immediate shutdown

2. **Short Circuit Detection**
   - Pre-operation test on all pins
   - Continuous monitoring during operation
   - Per-pin detection and reporting

3. **Voltage Monitoring**
   - VCC sense via ADC
   - OVP: >5.5V triggers shutdown
   - UVP: <1.0V triggers warning

4. **Temperature Monitoring**
   - Board temperature via internal sensor
   - Warning at 70°C
   - Shutdown at 85°C

### Safety Flow

```
Operation Request
        │
        ▼
┌───────────────────┐
│ Pre-op Check      │
│ • Short test      │
│ • Voltage check   │
│ • Current check   │
└─────────┬─────────┘
          │
    ┌─────┴─────┐
    │  Pass?    │
    └─────┬─────┘
     Yes  │  No
     ┌───┴───┐
     ▼       ▼
┌─────────┐ ┌─────────────────┐
│Execute  │ │ Emergency       │
│Operation│ │ Shutdown        │
└────┬────┘ │ • Disable VCC   │
     │      │ • Disable VPP   │
     ▼      │ • Log error     │
┌─────────┐ │ • Alert user    │
│Monitor  │ └─────────────────┘
│Current  │
└────┬────┘
     │
    ┌─┴──────────┐
    │ Current OK? │
    └─────┬───────┘
     Yes  │  No
     ┌───┴───┐
     ▼       ▼
  Done   Shutdown
```

### Safety Thresholds

| Parameter | Warning | Critical | Action |
|-----------|---------|----------|--------|
| Current | >400mA | >500mA | Shutdown at >600mA |
| VCC Voltage | <1.5V or >4.0V | <1.2V or >5.5V | Shutdown |
| Temperature | >70°C | >85°C | Shutdown |
| Short Circuit | - | Any | Immediate shutdown |

---

## Protocol Handlers

### SPI Flash Protocol

| Parameter | Value |
|-----------|-------|
| Max Frequency | 80MHz |
| Modes | 0-3 (CPOL/CPHA) |
| Bit Order | MSB/LSB first |
| CS Management | Hardware or software |

**Supported Operations:**
- Read (normal, fast, dual, quad)
- Write (page program)
- Erase (sector, block, chip)
- Read ID (JEDEC, unique ID)
- Read status registers

### I2C EEPROM Protocol

| Parameter | Value |
|-----------|-------|
| Max Frequency | 1MHz (Fast Mode+) |
| Addressing | 7-bit / 10-bit |
| Timeout | Configurable |

**Supported Operations:**
- Sequential read/write
- Page write
- Address auto-increment

### JTAG Protocol

| Parameter | Value |
|-----------|-------|
| Max Frequency | 25MHz |
| TAP States | Full support |
| IR Length | Up to 8 bits |

**Supported Operations:**
- BYPASS mode
- IDCODE scan
- IR/DR shift
- Chain scan

### SWD Protocol

| Parameter | Value |
|-----------|-------|
| Max Frequency | 50MHz |
| Turnaround | Configurable |
| ACK Retry | 3 attempts |

**Supported Operations:**
- DP/AP register access
- Memory read/write
- CPU halt/resume
- Register read/write
- Breakpoint/watchpoint

---

## Memory Map

### ESP32-S3 Flash Layout

| Offset | Size | Content |
|--------|------|---------|
| 0x00000 | 48KB | Bootloader |
| 0x0C000 | 4KB | Partition table |
| 0x0D000 | 4KB | NVS |
| 0x0E000 | 4KB | Phy init data |
| 0x10000 | 1MB | App partition |
| 0x110000 | - | SPIFFS (chip DB) |

### RP2350 Flash Layout

| Offset | Size | Content |
|--------|------|---------|
| 0x10000000 | 128KB | Bootloader |
| 0x10040000 | 128KB | Flash main |
| 0x20000000 | 520KB | SRAM |

### Parallel Bus Shared Memory

| Address | Size | Description |
|---------|------|-------------|
| 0x0000 | 256B | Register area |
| 0x0100 | 4KB | TX buffer |
| 0x1100 | 4KB | RX buffer |

---

## Boot Sequence

### ESP32-S3 Boot

```
1. ROM Boot
   ├── Initialize minimal hardware
   ├── Check boot mode (SPI, UART, etc.)
   └── Load second-stage bootloader

2. Second-Stage Bootloader
   ├── Initialize Flash
   ├── Load partition table
   ├── Check app partition
   └── Jump to app

3. Application
   ├── Initialize FreeRTOS
   ├── Initialize drivers
   │   ├── GPIO
   │   ├── I2C (INA219)
   │   ├── SPI (internal flash)
   │   └── Parallel bus
   ├── Initialize safety system
   ├── Initialize web server
   ├── Initialize WiFi
   ├── Wait for RP2350
   └── Ready
```

### RP2350 Boot

```
1. ROM Boot
   ├── Check USB (DFU mode)
   ├── Check flash boot
   └── Jump to flash

2. Application
   ├── Initialize PIO
   ├── Initialize GPIO
   ├── Initialize USB (Picoprobe)
   ├── Initialize parallel bus
   └── Wait for commands
```

### Mutual Initialization

```
ESP32                           RP2350
  │                                │
  │─── Reset ─────────────────────►│
  │                                │
  │◄─── Ready (GPIO) ─────────────│
  │                                │
  │─── Parallel bus init ─────────►│
  │                                │
  │◄─── Status OK ────────────────│
  │                                │
  │   Parallel bus operational     │
```

---

## Recovery Modes

### RP2350 Recovery

| Scenario | Detection | Recovery |
|----------|-----------|----------|
| QSPI corrupted | ESP32 detects no response | ESP32 flashes RP2350 via SWD |
| Flash corrupted | RP2350 boots to ROM | USB DFU mode active |
| Factory reset | No valid app | User drags UF2 |

### ESP32 Recovery

| Scenario | Detection | Recovery |
|----------|-----------|----------|
| Flash corrupted | RP2350 detects no UART | RP2350 flashes ESP32 via UART |
| Boot loop | Watchdog timeout | Auto-recovery mode |

### Manual Recovery

```
1. Hold BOOT button on ESP32
2. Press and release RESET
3. ESP32 enters UART download mode
4. Flash via esptool.py:
   esptool.py --chip esp32s3 write_flash 0x0 bootloader.bin
```

---

## Chip Database

### Database Format (JSON)

```json
{
  "chips": [
    {
      "id": "w25q128",
      "name": "Winbond W25Q128",
      "manufacturer": "Winbond",
      "type": "spi_flash",
      "jedec_id": "EF4018",
      "size_bytes": 16777216,
      "page_size": 256,
      "sector_size": 4096,
      "block_size": 65536,
      "vcc_min_mv": 2700,
      "vcc_max_mv": 3600,
      "vpp_mv": 0,
      "max_freq_mhz": 133,
      "protocol": "spi",
      "notes": "Common 16MB SPI flash"
    }
  ]
}
```

### Auto-Detection Flow

```
1. Apply target voltage
2. Read JEDEC ID (SPI: 9F command)
3. Match against database
4. If match:
   ├── Configure protocol
   ├── Read unique ID if supported
   └── Return chip info
5. If no match:
   └── Return unknown with raw ID
```

---

## Revision History

| Version | Date | Changes |
|---------|------|---------|
| 1.0.0 | 2026-03-31 | Initial specification |

---

## References

- [ESP32-S3 Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf)
- [RP2350 Datasheet](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf)
- [TXS0108E Datasheet](https://www.ti.com/lit/ds/symlink/txs0108e.pdf)
- [INA219 Datasheet](https://www.ti.com/lit/ds/symlink/ina219.pdf)
- [MC34063 Datasheet](https://www.onsemi.com/pdf/datasheet/mc34063a-d.pdf)
