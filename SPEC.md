# UHPEngine - Universal Hardware Programmer Engine
## Complete Technical Specification v1.0

---

## 1. SYSTEM OVERVIEW

UHPEngine is an open-source, modular, high-performance universal hardware programmer designed for maximum versatility, safety, and accessibility.

### Key Features
- **Dual-MCU Architecture**: ESP32-S3 (Master) + RP2350 (Slave PIO Engine)
- **16 Universal Programmable Pins**: VCC/VPP/GND/DATA/HI-Z/PULL-UP/PULL-DOWN
- **Multi-Protocol Support**: SPI, I2C, JTAG, SWD, UART, 1-Wire
- **Parallel Flash Support**: x8/x16 parallel flash programming
- **Safety First**: Hardware overcurrent/overvoltage protection with <1µs response
- **Modular Design**: Swappable adapters with auto-detection
- **Dual Connectivity**: USB-C device + separate USB for Picoprobe mode
- **Web UI + CLI**: Modern interface options
- **OTA Updates**: GitHub-based firmware synchronization

---

## 2. ARCHITECTURE

```
┌─────────────────────────────────────────────────────────────────────────┐
│                           ESP32-S3 (MASTER)                            │
│  ┌─────────────────────────────────────────────────────────────────┐  │
│  │ Bootloader │ Web Server │ OTA │ CLI │ Safety Monitor │ Protocols│  │
│  └─────────────────────────────────────────────────────────────────┘  │
│                              │                                          │
│                    8-bit Parallel Bus (3.3V, 20-40MHz)                  │
│                              │                                          │
│  ┌─────────────────────────────────────────────────────────────────┐  │
│  │                    RP2350 (SLAVE - PIO ENGINE)                  │  │
│  │  8× PIO State Machines: SPI │ I2C │ JTAG │ SWD │ UART │ 1W    │  │
│  └─────────────────────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────────────────────┘
                              │
┌─────────────────────────────┴─────────────────────────────────────────┐
│                      PIN MATRIX (16 PINS)                              │
│  ┌─────────┐ ┌─────────┐ ┌─────────┐ ┌─────────┐ ┌─────────┐          │
│  │HC595 ×4 │ │TXS0108E│ │MC34063  │ │INA219   │ │SM16306  │          │
│  │VCC/VPP/ │ │Level    │ │VCC Prog │ │Current  │ │LED      │          │
│  │GND Ctrl │ │Shifting │ │VPP 12V  │ │Monitor  │ │Driver   │          │
│  └─────────┘ └─────────┘ └─────────┘ └─────────┘ └─────────┘          │
└───────────────────────────────────────────────────────────────────────┘
```

---

## 3. PIN MATRIX

### 3.1 Pin States (7 total)
| State      | Description                              | Use Case              |
|------------|------------------------------------------|------------------------|
| VCC        | Programmable voltage (1.2V - 5.0V)      | Power target          |
| VPP        | Programming voltage (12V)                | EPROM writing         |
| GND        | Ground reference                         | Ground connection     |
| DATA       | Bidirectional via TXS0108E              | Signal transmission   |
| HI-Z       | High impedance (disconnected)           | Safe state            |
| PULL-UP    | Connected to VCC via 10K                | I2C pull-up          |
| PULL-DOWN  | Connected to GND via 10K                 | Active low signals    |

### 3.2 Voltage Selection (via HC595)
```
1.2V │ 1.5V │ 1.8V │ 2.0V │ 2.5V │ 3.0V │ 3.3V │ 3.6V │ 5.0V
```

---

## 4. BOOT SEQUENCE

### 4.1 Normal Boot
1. Power ON
2. Both MCUs boot from respective Flash
3. ESP32 initializes UART/SWD recovery interfaces
4. RP2350 initializes USB DFU interface
5. Parallel bus initialization
6. Mutual health check
7. Parallel bus diagnostic
8. GitHub sync check
9. Ready for operation

### 4.2 Recovery Matrix
| Failure | Detection | Recovery |
|---------|-----------|---------|
| RP2350 QSPI corrupted | ESP32 no response on parallel bus | ESP32 flashes RP2350 via SWD |
| ESP32 Flash corrupted | RP2350 no UART activity | RP2350 flashes ESP32 via UART |
| Both corrupted (factory) | No USB serial on either | User drags UF2 to RP2350 |
| Parallel bus failure | Self-diagnostic error | Fallback to serial mode |

---

## 5. SAFETY SYSTEM

### 5.1 Pre-Operation Sequence
1. Target VCC detection/sensing
2. Sequential short circuit test (each pin)
3. VCC rail test with current monitoring
4. VPP rail test
5. Voltage verification (ADC)
6. Chip ID verification (optional)

### 5.2 Protection Response
| Threat | Detection | Response Time | Action |
|--------|-----------|---------------|--------|
| Short Circuit (VCC-GND) | INA219 >500mA | <1µs | All pins → HI-Z |
| Overvoltage (>6.5V) | MCP1792 | <10µs | Disable VCC/VPP |
| Undervoltage (<2.5V) | MCP1792 | <10µs | Disable outputs |
| Overcurrent (>500mA) | INA219 | <1µs | Disable pins |

---

## 6. COMMUNICATION PROTOCOL

### 6.1 Parallel Bus (ESP32 ↔ RP2350)
```
Signal:  DATA[7:0] + /WR + /RD + /CS + /INT + RST
Voltage: 3.3V
Speed:   20-40MHz
```

### 6.2 Command Format
```c
typedef struct {
    uint8_t  cmd;        // Command opcode
    uint8_t  pin_start;   // Start pin
    uint8_t  pin_count;   // Pin count
    uint8_t  flags;       // Direction, IE, etc.
    uint32_t param1;      // Protocol-specific
    uint32_t param2;      // Protocol-specific
    uint32_t length;      // Data length
    uint32_t address;     // Target address
} cmd_packet_t;
```

### 6.3 Commands
```c
CMD_NOP           = 0x00
CMD_SET_PIN_MODE  = 0x01
CMD_SET_ALL_PINS  = 0x02
CMD_SPI_TRANSFER  = 0x10
CMD_I2C_TRANSFER  = 0x11
CMD_JTAG_SHIFT    = 0x12
CMD_SWD_TRANSFER  = 0x13
CMD_UART_TX       = 0x14
CMD_GPIO_READ     = 0x20
CMD_GPIO_WRITE    = 0x21
CMD_DELAY_US      = 0x30
CMD_DELAY_MS      = 0x31
CMD_STREAM_START  = 0x40
CMD_STREAM_STOP   = 0x41
CMD_GET_STATUS    = 0xF0
CMD_RESET         = 0xFF
```

---

## 7. PIO STATE MACHINES

| SM | Protocol | Max Speed | Purpose |
|----|----------|-----------|---------|
| SM0 | SPI | 50MHz | Flash/EEPROM programming |
| SM1 | I2C | 1MHz | EEPROM/Sensor communication |
| SM2 | JTAG | 25MHz | ARM/FPGA debugging |
| SM3 | SWD | 50MHz | ARM Cortex-M debugging |
| SM4 | UART | 10Mbps | Bootloader/Console |
| SM5 | 1-Wire | 125kbps | DS18B20, secure chips |
| SM6 | Parallel TX | 40MHz | x8/x16 parallel flash |
| SM7 | Parallel RX | 40MHz | x8/x16 parallel flash |

---

## 8. CHIP DATABASE FORMAT

```json
{
  "chip_db_version": "1.0.0",
  "chips": [
    {
      "id": "w25q128jvs",
      "name": "W25Q128JVSIQ",
      "manufacturer": "Winbond",
      "type": "SPI NOR Flash",
      "identification": {
        "jedec_id": "EF4018",
        "alt_ids": ["EF7018"]
      },
      "voltage": {
        "vcc_min_mv": 2700,
        "vcc_max_mv": 3600,
        "vpp_required": false
      },
      "geometry": {
        "size_bytes": 16777216,
        "page_size": 256,
        "sector_size": 4096,
        "block_size": 65536
      }
    }
  ]
}
```

---

## 9. WEB API ENDPOINTS

```
GET  /api/v1/status           - System status
GET  /api/v1/config           - Configuration
POST /api/v1/chip/detect      - Detect chip
POST /api/v1/flash/read       - Read flash
POST /api/v1/flash/write      - Write flash
POST /api/v1/flash/erase      - Erase flash
POST /api/v1/debug/connect   - Connect debug
POST /api/v1/debug/halt       - Halt CPU
POST /api/v1/debug/resume     - Resume CPU
GET  /api/v1/debug/registers  - Read registers
GET  /api/v1/debug/memory     - Read memory
POST /api/v1/pins/config       - Configure pins
```

---

## 10. CONNECTIVITY

### 10.1 USB Interfaces
| USB Port | Device | Purpose |
|----------|--------|---------|
| USB-C (ESP32) | USB CDC + Web Server | Main interface |
| USB-C (RP2350) | Picoprobe | Direct debug probe |

### 10.2 Network
- WiFi 802.11 b/g/n
- OTA firmware updates
- GitHub synchronization
- Remote control

---

## 11. HARDWARE SPECIFICATIONS

### 11.1 Power Management
| Component | Specification |
|-----------|---------------|
| Input | USB 5V @ 500mA max |
| VCC Regulation | MC34063 Buck-Boost (1.2-5V @ 500mA) |
| VPP Generation | MC34063 Boost (12V @ 50mA) |
| Current Monitor | INA219 (0-1.6A, ±1%) |
| Voltage Supervisor | MCP1792 (OVP 6.5V, UVP 2.5V) |

### 11.2 Level Shifting
| Component | Specification |
|-----------|---------------|
| TXS0108E | 8-channel bidirectional |
| VCCA | 1.4V - 3.6V (RP2350 side) |
| VCCB | 1.65V - 5.5V (Target side) |

---

## 12. PROJECT STRUCTURE

```
UHPEngine/
├── firmware/
│   ├── esp32s3/
│   │   ├── main/
│   │   │   ├── app_main.c
│   │   │   ├── config/
│   │   │   ├── comm/
│   │   │   ├── protocols/
│   │   │   ├── safety/
│   │   │   ├── web/
│   │   │   ├── cli/
│   │   │   ├── chip_db/
│   │   │   └── debug/
│   │   ├── bootloader/
│   │   └── components/
│   │
│   └── rp2350/
│       ├── src/
│       │   ├── main.c
│       │   ├── pio/
│       │   └── protocols/
│       └── include/
│
├── software/
│   ├── python/uhpe/
│   ├── cli/
│   └── tools/
│
├── web/
│   └── src/
│
└── docs/
```

---

## 13. VERSION HISTORY

| Version | Date | Changes |
|---------|------|---------|
| 1.0.0 | 2026-03-31 | Initial specification |

---

## 14. LICENSE

MIT License - See LICENSE file
