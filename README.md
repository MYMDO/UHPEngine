# UHPEngine - Universal Hardware Programmer Engine

## Overview

**UHPEngine** is an open-source, modular, high-performance universal hardware programmer designed for maximum versatility, safety, and accessibility. It combines the power of ESP32-S3 and RP2350 microcontrollers to create a professional-grade programming tool.

## Key Features

### Architecture
- **Dual-MCU Architecture**: ESP32-S3 (Master) + RP2350 (Slave PIO Engine)
- **8-bit Parallel Bus**: High-speed communication between MCUs at 20-40MHz
- **16 Universal Programmable Pins**: VCC/VPP/GND/DATA/HI-Z/PULL-UP/PULL-DOWN

### Protocols
- **SPI**: Up to 80MHz
- **I2C**: Up to 1MHz (Fast Mode+)
- **JTAG**: Up to 25MHz
- **SWD**: Up to 50MHz (ARM Cortex-M debugging)
- **UART**: Up to 10Mbps
- **1-Wire**: 125kbps
- **Parallel Flash**: x8/x16 support

### Safety Features
- Hardware overcurrent protection (<1µs response)
- Overvoltage/undervoltage detection
- Short circuit pre-test for each pin
- Chip ID verification
- Safety watchdog system

### Connectivity
- USB-C device interface
- Separate USB for Picoprobe mode (direct RP2350-to-PC)
- WiFi for OTA updates
- Web UI + CLI interface

## Hardware Components

| Component | Part | Purpose |
|-----------|------|---------|
| Master MCU | ESP32-S3-WROOM-1U | Web server, protocols, safety |
| PIO Engine | RP2350A | Real-time pin control, PIO state machines |
| Level Shifters | 2× TXS0108E | Bidirectional 1.4V-5.5V translation |
| Power | MC34063 ×2 | Programmable VCC (1.2-5V) + VPP (12V) |
| Current Monitor | INA219 | Real-time current sensing |
| Voltage Supervisor | MCP1792 | OVP/UVP protection |

## Pin Matrix

Each of the 16 pins can be independently configured as:

| State | Description |
|-------|-------------|
| VCC | Programmable voltage (1.2V - 5.0V) |
| VPP | Programming voltage (12V for EPROM) |
| GND | Ground reference |
| DATA | Bidirectional via TXS0108E |
| HI-Z | High impedance (disconnected) |
| PULL-UP | Connected to VCC via 10K resistor |
| PULL-DOWN | Connected to GND via 10K resistor |

## Quick Start

### Installation

```bash
# Clone the repository
git clone https://github.com/uhpe/uhpe-engine.git
cd uhpe-engine

# Install Python dependencies
pip install pyserial

# Install ESP32-S3 toolchain
# (See ESP-IDF documentation)

# Install RP2350 toolchain
# (See Raspberry Pi Pico documentation)
```

### Building

```bash
# Build ESP32-S3 firmware
cd firmware/esp32s3
idf.py build

# Build RP2350 firmware
cd firmware/rp2350
mkdir build && cd build
cmake ..
make
```

### Flashing

```bash
# Flash ESP32
idf.py -p /dev/ttyUSB0 flash

# Flash RP2350 (via USB drag-and-drop or picotool)
cp build/uhpe_rp2350.uf2 /media/RPI-RP2/
```

### Using the CLI

```bash
# List available devices
python software/cli/uhpe_cli.py list

# Get system status
python software/cli/uhpe_cli.py status

# Detect chip
python software/cli/uhpe_cli.py detect

# Read flash
python software/cli/uhpe_cli.py read 0x00000 4096 -o dump.bin

# Write flash
python software/cli/uhpe_cli.py write firmware.bin -a 0x00000 -v

# Erase flash
python software/cli/uhpe_cli.py erase 0x00000 4096 -m sector

# Set voltage
python software/cli/uhpe_cli.py voltage 3300

# SPI transfer
python software/cli/uhpe_cli.py spi -d "9F" -F 8000000

# I2C read
python software/cli/uhpe_cli.py i2c 0x50 -r -l 16

# ARM debug
python software/cli/uhpe_cli.py debug -c --halt
python software/cli/uhpe_cli.py debug -r 0 --mem-read 0x08000000
```

### Using the Python Library

```python
from uhpe import UHPEDevice, auto_connect

# Auto-connect
with auto_connect() as dev:
    # Get status
    status = dev.get_status()
    print(f"VCC: {status['vcc_mv']} mV")
    
    # Detect chip
    chip = dev.detect_chip()
    print(f"Chip: {chip.name}")
    
    # Read flash
    data = dev.read_flash(0x00000, 4096)
    
    # Write flash
    dev.write_flash(0x00000, firmware_data, verify=True)
    
    # ARM debug
    dev.swd_connect()
    dev.swd_halt()
    reg = dev.swd_read_reg(0)  # Read R0
```

## Web Interface

Once connected via USB, open a browser to:
```
http://<device-ip>
```

Features:
- Real-time pin status visualization
- Flash operations with progress tracking
- ARM debugging interface
- Chip database browser
- Firmware update interface

## Boot Sequence

1. Power ON
2. ESP32-S3 initializes UART/SWD recovery
3. RP2350 initializes USB DFU (factory mode)
4. Parallel bus establishment
5. Mutual health check
6. Parallel bus diagnostic
7. GitHub sync check
8. Ready for operation

## Recovery Modes

| Scenario | Detection | Recovery |
|----------|-----------|----------|
| RP2350 QSPI corrupted | ESP32 detects no response | ESP32 flashes RP2350 via SWD |
| ESP32 Flash corrupted | RP2350 detects no UART activity | RP2350 flashes ESP32 via UART |
| Both corrupted (factory) | No USB serial on either | User drags UF2 to RP2350 |
| Parallel bus failure | Self-diagnostic error | Fallback to serial mode |

## Project Structure

```
UHPEngine/
├── firmware/
│   ├── esp32s3/          # ESP32-S3 master firmware
│   │   ├── main/         # Application code
│   │   │   ├── config/   # Configuration
│   │   │   ├── comm/     # Communication
│   │   │   ├── safety/   # Safety monitoring
│   │   │   ├── protocols/# Protocol handlers
│   │   │   ├── web/     # Web server
│   │   │   └── chip_db/  # Chip database
│   │   └── bootloader/   # Bootloader
│   │
│   └── rp2350/           # RP2350 PIO firmware
│       └── src/
│           ├── main.c    # Main application
│           └── pio/      # PIO programs
│
├── software/
│   ├── python/          # Python library
│   │   └── uhpe/       # Main package
│   └── cli/            # CLI tool
│
├── hardware/            # PCB designs (future)
│
├── docs/               # Documentation
│
└── tests/             # Test suites
```

## Supported Chips

### SPI Flash
- Winbond W25Qxx series
- Micron MT25Q series
- Macronix MX25R series
- Gigadevice GD25Q series

### I2C EEPROM
- Microchip 24AA/24LC series
- ST M24Cxx series

### ARM Microcontrollers (via SWD)
- STM32 Cortex-M series
- NXP LPC series
- Raspberry Pi RP2040
- Nordic nRF series

## Performance

| Operation | UHPEngine | CH341A | TL866 |
|----------|-----------|--------|-------|
| Read 16MB Flash | ~4s | ~45s | ~8s |
| Write 16MB Flash | ~15s | ~3min | ~30s |
| SWD Connect | <100ms | N/A | N/A |

## License

MIT License - See LICENSE file

## Contributing

Contributions welcome! Please read CONTRIBUTING.md for guidelines.

## Links

- [Documentation](docs/)
- [Chip Database](firmware/esp32s3/main/chip_db/)
- [Issue Tracker](https://github.com/uhpe/uhpe-engine/issues)
- [Discussions](https://github.com/uhpe/uhpe-engine/discussions)

---

**UHPEngine** - Program Anything, Anywhere, Safely.
