# UHPEngine - Universal Hardware Programmer Engine

<p align="center">
  <img src="https://img.shields.io/badge/ESP32--S3-✓-blue?style=for-the-badge" alt="ESP32-S3">
  <img src="https://img.shields.io/badge/RP2350-PIO-✓-orange?style=for-the-badge" alt="RP2350">
  <img src="https://img.shields.io/badge/License-MIT-green?style=for-the-badge" alt="License">
  <img src="https://img.shields.io/badge/Version-1.0.0-blue?style=for-the-badge" alt="Version">
</p>

<p align="center">
  <strong>Open-source, modular, high-performance universal hardware programmer</strong><br>
  ESP32-S3 Master Controller + RP2350 PIO Engine
</p>

<p align="center">
  <a href="https://github.com/MYMDO/UHPEngine/releases">
    <img src="https://img.shields.io/github/v/release/MYMDO/UHPEngine?style=flat-square" alt="Release">
  </a>
  <a href="https://github.com/MYMDO/UHPEngine/stargazers">
    <img src="https://img.shields.io/github/stars/MYMDO/UHPEngine?style=flat-square" alt="Stars">
  </a>
  <a href="https://github.com/MYMDO/UHPEngine/network/members">
    <img src="https://img.shields.io/github/forks/MYMDO/UHPEngine?style=flat-square" alt="Forks">
  </a>
  <a href="https://github.com/MYMDO/UHPEngine/issues">
    <img src="https://img.shields.io/github/issues/MYMDO/UHPEngine?style=flat-square" alt="Issues">
  </a>
</p>

---

## ✨ Features

### 🔧 Hardware Architecture
| Component | Specification |
|-----------|---------------|
| **Master MCU** | ESP32-S3-WROOM-1U (240MHz, WiFi+BT, USB) |
| **PIO Engine** | RP2350A (150MHz, 12 PIO state machines) |
| **Bus** | 8-bit Parallel @ 20-40MHz |
| **Pins** | 16 universal programmable pins |
| **Voltage** | VCC: 1.2-5.0V, VPP: 12V |
| **Max Current** | 500mA (protected) |

### 📡 Supported Protocols
| Protocol | Max Speed | Applications |
|----------|-----------|--------------|
| **SPI** | 80MHz | Flash, EEPROM, Sensors |
| **I2C** | 1MHz | EEPROM, Sensors, RTC |
| **JTAG** | 25MHz | CPLD, FPGA, CPUs |
| **SWD** | 50MHz | ARM Cortex-M Debug |
| **UART** | 10Mbps | Console, Config |
| **1-Wire** | 125kbps | Temperature, Memory |

### 🛡️ Safety Features
- Hardware overcurrent protection (<1µs response)
- Overvoltage/undervoltage detection
- Short circuit pre-test for each pin
- Chip ID verification before operations
- Real-time current monitoring (INA219)
- Safety watchdog system

### 📡 Connectivity
- USB-C device interface
- Separate USB for Picoprobe mode
- WiFi for OTA updates and web UI
- Web UI + CLI + Python API

---

## 🚀 Quick Start

### Prerequisites

```bash
# ESP-IDF v5.x
# Raspberry Pi Pico SDK
# Python 3.8+
# Git
```

### Installation

```bash
# Clone the repository
git clone https://github.com/MYMDO/UHPEngine.git
cd UHPEngine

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

# Build RP2350 firmware
cd ../../firmware/rp2350
mkdir build && cd build
cmake ..
make
```

### Flashing

```bash
# Flash ESP32
idf.py -p /dev/ttyUSB0 flash monitor

# Flash RP2350 (drag & drop or picotool)
cp uhpe_rp2350.uf2 /media/RPI-RP2/
```

---

## 📖 Documentation

| Document | Description |
|----------|-------------|
| [SPEC.md](SPEC.md) | Full technical specification |
| [README.md](README.md) | This file |
| [software/cli/](software/cli/) | CLI documentation |
| [software/python/](software/python/) | Python API documentation |

---

## 💻 Usage

### CLI Tool

```bash
# List devices
python software/cli/uhpe_cli.py list

# Get system status
python software/cli/uhpe_cli.py status

# Detect chip
python software/cli/uhpe_cli.py detect

# Read flash (4096 bytes from address 0)
python software/cli/uhpe_cli.py read 0 4096 -o dump.bin

# Write flash
python software/cli/uhpe_cli.py write firmware.bin -a 0 -v

# Erase flash
python software/cli/uhpe_cli.py erase 0 4096

# Set voltage
python software/cli/uhpe_cli.py voltage 3300

# SPI transfer
python software/cli/uhpe_cli.py spi -d "9F" -F 8000000

# I2C read
python software/cli/uhpe_cli.py i2c 0x50 -r -l 16

# ARM debug
python software/cli/uhpe_cli.py debug --halt
python software/cli/uhpe_cli.py debug -r 0 --pc
```

### Python Library

```python
from uhpe import UHPEngine, auto_connect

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

### Web Interface

Access via browser at `http://<device-ip>` or connect via USB and use the local web server:

- Real-time status monitoring
- Flash operations with progress
- Chip database browser
- Firmware OTA updates

---

## 🗂️ Project Structure

```
UHPEngine/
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
│   └── rp2350/               # RP2350 PIO Engine
│       └── src/
│           ├── main.c         # Main application
│           └── pio/            # PIO state machines
│
├── software/
│   ├── python/uhpe/          # Python API library
│   └── cli/                   # CLI tool
│
├── web/
│   └── index.html             # Standalone web UI
│
├── docs/                      # Documentation (planned)
│
├── SPEC.md                   # Technical specification
└── README.md                  # This file
```

---

## 📋 Supported Devices

### SPI Flash
- Winbond W25Qxx, W25Xxx
- Micron MT25Q, N25Q
- Macronix MX25R, MX25L
- Gigadevice GD25Q
- ISSI IS25LQ

### I2C EEPROM
- Microchip 24AA/24LC/24FC
- ST M24Cxx
- ON Semiconductor CAT24Cxx

### ARM MCUs (SWD)
- STM32F0/F1/F2/F3/F4/F7/L0/L1/L4/WB
- NXP LPC/MKL/Kinetis
- Raspberry Pi RP2040
- Nordic nRF51/nRF52

---

## 🔄 Recovery Modes

| Failure | Detection | Recovery |
|---------|----------|----------|
| RP2350 QSPI corrupted | ESP32 no response | ESP32 flashes RP2350 via SWD |
| ESP32 Flash corrupted | RP2350 no UART | RP2350 flashes ESP32 via UART |
| Both corrupted | No USB on either | User drags UF2 to RP2350 |
| Parallel bus failure | Self-diagnostic | Fallback to serial mode |

---

## ⚡ Performance

| Operation | UHPEngine | CH341A | TL866II+ |
|-----------|-----------|--------|----------|
| Read 16MB Flash | ~4s | ~45s | ~8s |
| Write 16MB Flash | ~15s | ~3min | ~30s |
| SWD Connect | <100ms | N/A | N/A |
| Chip Detect | <500ms | ~2s | ~5s |

---

## 🤝 Contributing

Contributions are welcome! Please:

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/amazing`)
3. Commit changes (`git commit -m 'Add amazing feature'`)
4. Push to branch (`git push origin feature/amazing`)
5. Open a Pull Request

---

## 📄 License

MIT License - see [LICENSE](LICENSE) file.

---

## 🙏 Acknowledgments

- ESP32-S3 by Espressif
- RP2350/Pico SDK by Raspberry Pi
- Black Magic Probe for SWD inspiration
- OpenOCD for debug protocol reference

---

<p align="center">
  <strong>UHPEngine</strong> — Program Anything, Anywhere, Safely.
</p>
