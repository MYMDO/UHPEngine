# UniLab Pro

## Universal Instrument Modular Platform Engine

<p align="center">
  <img src="https://img.shields.io/badge/ESP32--S3-WiFi+BLE-blue?style=for-the-badge" alt="ESP32-S3">
  <img src="https://img.shields.io/badge/RP2350-PIO×12-orange?style=for-the-badge" alt="RP2350">
  <img src="https://img.shields.io/badge/License-GPL--v3-blue?style=for-the-badge" alt="License">
  <img src="https://img.shields.io/badge/Version-2.0-green?style=for-the-badge" alt="Version">
</p>

<p align="center">
  <strong>Universal open-source instrument platform for chip programming, logic analysis, oscilloscope, and protocol debugging</strong><br>
  ESP32-S3 + RP2350B · WiFi AP (no drivers) · JEDEC auto-detect · 4,847 chip entries
</p>

<p align="center">
  <a href="https://github.com/MYMDO/UniLabPro/releases">
    <img src="https://img.shields.io/github/v/release/MYMDO/UniLabPro?style=flat-square" alt="Release">
  </a>
  <a href="https://github.com/MYMDO/UniLabPro/stargazers">
    <img src="https://img.shields.io/github/stars/MYMDO/UniLabPro?style=flat-square" alt="Stars">
  </a>
  <a href="https://github.com/MYMDO/UniLabPro/network/members">
    <img src="https://img.shields.io/github/forks/MYMDO/UniLabPro?style=flat-square" alt="Forks">
  </a>
  <a href="https://github.com/MYMDO/UniLabPro/issues">
    <img src="https://img.shields.io/github/issues/MYMDO/UniLabPro?style=flat-square" alt="Issues">
  </a>
</p>

---

## Features

### Hardware Architecture
| Component | Specification |
|-----------|---------------|
| **Master MCU** | ESP32-S3-WROOM-1U (240MHz, WiFi+BT, USB OTG) |
| **PIO Engine** | RP2350B (150MHz, 12 PIO state machines, DMA×12) |
| **Bus** | SPI 8-bit Parallel @ 20-40MHz DMA |
| **Voltage** | VCC: 1.2-5.5V (MCP4728 DAC), Vpp: 5-14V (MT3608 boost) |
| **Protection** | INA219 overcurrent (50μs trip), OVP/UVP |

### Supported Protocols
| Protocol | Speed | Applications |
|----------|-------|--------------|
| **SPI** | 80MHz | Flash, EEPROM, Sensors |
| **I²C** | 1MHz | EEPROM, Sensors, RTC |
| **JTAG** | 25MHz | CPLD, FPGA, CPUs |
| **SWD** | 50MHz | ARM Cortex-M Debug |
| **UART** | 10Mbps | Console, Config |
| **1-Wire** | 125kbps | Temperature, Memory |
| **MicroWire** | 10MHz | EEPROM, FLASH |
| **ISP** | 10MHz | AVR microcontrollers |
| **ICSP** | 10MHz | PIC microcontrollers |
| **Parallel NOR/NAND** | 20MHz | Legacy flash chips |
| **TPI** | 5MHz | ATtiny10/11 |
| **SWIM** | 2MHz | STM8 microcontrollers |

### Built-in Instruments
| Instrument | Specification |
|------------|---------------|
| **Logic Analyzer** | 16ch PIO · 500 MSPS · 8 protocol decoders |
| **Oscilloscope** | 2ch ADC + PIO · 100 MSPS · FFT analysis |
| **Signal Generator** | DDS · 12-bit DAC · 8 waveforms · AM/FM/PM/FSK/PWM/Sweep · 25 MHz |
| **Protocol Analyzer** | Real-time SPI/I²C/UART decode · timing diagram |

### Safety Features
- Hardware overcurrent protection (<50μs response)
- INA219 real-time current monitoring
- Short circuit pre-test for each pin
- Chip ID verification before operations
- Vcc auto-shutoff after operation completes

### Connectivity
- **WiFi AP**: No drivers needed — open browser, connect to 192.168.4.1
- **USB CDC**: Fallback connection via /dev/ttyACM0
- **Web UI**: Real-time monitoring, flash operations, chip database
- **OTA Updates**: Dual-target firmware update via WiFi

---

## Quick Start

### Prerequisites

```bash
# ESP-IDF v5.x
# Raspberry Pi Pico SDK v2.x
# Python 3.8+
# Git
```

### Installation

```bash
# Clone the repository
git clone https://github.com/MYMDO/UniLabPro.git
cd UniLabPro

# Install Python dependencies
pip install pyserial colorama

# Initialize ESP-IDF submodules
git submodule update --init --recursive
```

### Building

```bash
# Build ESP32-S3 firmware
cd firmware/esp32s3
idf.py build

# Build RP2350B firmware
cd ../../firmware/rp2350
mkdir build && cd build
cmake ..
make
```

### Flashing

```bash
# Flash ESP32
idf.py -p /dev/ttyACM0 flash monitor

# Flash RP2350B (drag & drop or picotool)
cp unilab_rp2350.uf2 /media/RPI-RP2/
```

### Web Interface

Connect to WiFi AP `UniLab-Pro-01` (password: `unilab2024`) or connect via USB CDC, then open browser:

```
http://192.168.4.1
```

---

## Documentation

| Document | Description |
|----------|-------------|
| [SPEC.md](SPEC.md) | Full technical specification |
| [README.md](README.md) | This file |
| [software/cli/](software/cli/) | CLI documentation |
| [software/python/](software/python/) | Python API documentation |

---

## Usage

### Web Interface

Access via browser at `http://192.168.4.1` (WiFi AP) or via USB CDC:

- **Dashboard**: System overview, platform info, auto-detection
- **Chip Database**: Browse 4,847+ supported chips with filtering
- **Operations**: Read, write, erase, verify flash memory
- **Hex Editor**: View and edit memory contents
- **Logic Analyzer**: 16-channel protocol decode
- **Oscilloscope**: 2-channel waveform capture with FFT
- **Signal Generator**: DDS waveform generation
- **Protocol Analyzer**: Real-time protocol debugging
- **Firmware Manager**: OTA firmware updates
- **Settings**: Configure protocols, WiFi, power

### CLI Tool

```bash
# List devices
python software/cli/unilab_cli.py list

# Get system status
python software/cli/unilab_cli.py status

# Detect chip
python software/cli/unilab_cli.py detect

# Read flash (4096 bytes from address 0)
python software/cli/unilab_cli.py read 0 4096 -o dump.bin

# Write flash
python software/cli/unilab_cli.py write firmware.bin -a 0 -v

# Erase flash
python software/cli/unilab_cli.py erase 0 4096

# Set voltage
python software/cli/unilab_cli.py voltage 3300

# SPI transfer
python software/cli/unilab_cli.py spi -d "9F" -F 8000000

# I²C read
python software/cli/unilab_cli.py i2c 0x50 -r -l 16

# ARM debug
python software/cli/unilab_cli.py debug --halt
python software/cli/unilab_cli.py debug -r 0 --pc
```

### Python Library

```python
from unilab import UniLabPro, auto_connect

# Auto-connect to first available device
with auto_connect() as dev:
    # Get system status
    status = dev.get_status()
    print(f"VCC: {status['vcc_mv']}mV, Current: {status['current_ma']}mA")
    
    # Detect chip
    chip = dev.detect_chip()
    print(f"Detected: {chip.name}")
    
    # Read flash
    data = dev.read_flash(0x00000, 4096)
    
    # Write flash with verification
    dev.write_flash(0x00000, firmware_data, verify=True)
    
    # ARM debugging via SWD
    dev.swd_connect()
    dev.swd_halt()
    pc = dev.swd_read_reg(15)  # Program Counter
    print(f"PC: 0x{pc:08X}")
```

---

## Project Structure

```
UniLabPro/
├── firmware/
│   ├── esp32s3/              # ESP32-S3 Master Firmware
│   │   └── main/
│   │       ├── config/        # Configuration files
│   │       ├── comm/          # Parallel bus driver
│   │       ├── safety/        # Safety monitoring
│   │       ├── protocols/     # SPI, I2C, JTAG, SWD
│   │       ├── web/           # Web server & REST API
│   │       └── chip_db/       # Chip database
│   │
│   └── rp2350/               # RP2350B PIO Engine
│       └── src/
│           ├── main.c         # Main application
│           └── pio/            # PIO state machines
│
├── software/
│   ├── python/unilab/        # Python API library
│   └── cli/                   # CLI tool
│
├── web/
│   └── index.html             # Standalone web UI
│
├── docs/                      # Documentation
│
├── SPEC.md                   # Technical specification
├── README.md                  # This file
└── LICENSE                   # GPL v3 / CERN OHL v2
```

---

## Supported Devices

### SPI Flash
- Winbond W25Qxx, W25Xxx, W25QJV
- Micron MT25Q, N25Q
- Macronix MX25R, MX25L, MX25L12835F
- GigaDevice GD25Q
- EON EN25Q
- ISSI IS25LQ

### I²C EEPROM
- Microchip 24AA/24LC/24FC, AT24C256, AT24C512, 24LC512
- ST M24Cxx

### AVR Microcontrollers (ISP)
- ATmega328P, ATmega2560
- ATtiny85, ATtiny10
- And more via HVSP

### ARM MCUs (SWD)
- STM32F0/F1/F2/F3/F4/F7/L0/L1/L4/WB
- NXP LPC/MKL/Kinetis
- Raspberry Pi RP2040
- Nordic nRF51/nRF52
- Espressif ESP32-S3

### PIC Microcontrollers (ICSP)
- PIC16F877A
- And more via HV

### Other
- DS18B20 (1-Wire)
- STM8S103F3 (SWIM)
- SST39SF040, AM29F010 (Parallel NOR)
- Various MicroWire EEPROMs

---

## Recovery Modes

| Failure | Detection | Recovery |
|---------|----------|----------|
| RP2350B QSPI corrupted | ESP32-S3 no response | ESP32-S3 flashes RP2350B via SWD |
| ESP32-S3 Flash corrupted | RP2350B no UART | RP2350B flashes ESP32-S3 via UART |
| Both corrupted | No USB on either | User drags UF2 to RP2350B |
| Parallel bus failure | Self-diagnostic | Fallback to serial mode |

---

## Performance Comparison

| Operation | UniLab Pro | CH341A | TL866II+ | Bus Pirate | J-Link |
|-----------|-----------|--------|---------|------------|--------|
| Read 16MB Flash | ~4s | ~45s | ~8s | ~3min | N/A |
| Write 16MB Flash | ~15s | ~3min | ~30s | ~15min | N/A |
| SWD Connect | <100ms | N/A | N/A | N/A | <200ms |
| Chip Detect | <500ms | ~2s | ~5s | ~10s | ~1s |
| Vcc auto 1.2-5.5V | Yes | No | No | No | No |
| Overcurrent protection | Yes | No | Limited | No | No |
| No PC drivers | Yes | No | No | Yes | No |

---

## Contributing

Contributions are welcome! Please:

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/amazing`)
3. Commit changes (`git commit -m 'Add amazing feature'`)
4. Push to branch (`git push origin feature/amazing`)
5. Open a Pull Request

---

## License

GPL v3 / CERN Open Hardware License v2 — see [LICENSE](LICENSE) file.

---

## Acknowledgments

- ESP32-S3 by Espressif
- RP2350/Pico SDK by Raspberry Pi
- Black Magic Probe for SWD inspiration
- OpenOCD for debug protocol reference

---

<p align="center">
  <strong>UniLab Pro</strong> — Universal Open-Source Instrument Platform<br>
  <a href="https://github.com/MYMDO/UniLabPro">github.com/MYMDO/UniLabPro</a>
</p>
