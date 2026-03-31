"""
UHPEngine Python Library
Universal Hardware Programmer Engine - Python API

This module provides a high-level Python interface for communicating
with the UHPEngine hardware programmer.
"""

import struct
import time
import logging
from typing import Optional, List, Dict, Any, Tuple
from enum import IntEnum

__version__ = "1.0.0"

class UHPError(Exception):
    """Base exception for UHPEngine errors"""
    pass

class UHPErrors(IntEnum):
    """Error codes from the device"""
    OK = 0
    INVALID_PARAM = -1
    TIMEOUT = -2
    BUS_ERROR = -3
    NO_DEVICE = -4
    TARGET_NOT_FOUND = -5
    CHIP_ID_MISMATCH = -6
    VERIFY_FAILED = -7
    OPERATION_FAILED = -8
    SAFETY_TRIGGERED = -9
    SHORT_CIRCUIT = -10
    OVERCURRENT = -11
    OVERVOLTAGE = -12
    UNDERVOLTAGE = -13
    FLASH_ERROR = -14
    NOT_SUPPORTED = -15
    OUT_OF_MEMORY = -16
    BUSY = -17

class PinMode(IntEnum):
    """Pin state modes"""
    HI_Z = 0
    VCC = 1
    VPP = 2
    GND = 3
    DATA_OUT = 4
    DATA_IN = 5
    PULL_UP = 6
    PULL_DOWN = 7

class Protocol(IntEnum):
    """Protocol types"""
    SPI = 0
    I2C = 1
    JTAG = 2
    SWD = 3
    UART = 4
    ONEWIRE = 5
    PARALLEL = 6

class Voltage(IntEnum):
    """Preset voltage values in mV"""
    V_1V2 = 1200
    V_1V5 = 1500
    V_1V8 = 1800
    V_2V0 = 2000
    V_2V5 = 2500
    V_3V0 = 3000
    V_3V3 = 3300
    V_3V6 = 3600
    V_5V0 = 5000

class SystemStatus(IntEnum):
    """System status codes"""
    OK = 0
    INITIALIZING = 1
    RP2350_DETECTED = 2
    RP2350_ERROR = 3
    BUS_ERROR = 4
    SAFETY_TRIGGERED = 5
    SHORT_CIRCUIT = 6
    OVERCURRENT = 7
    OVERTEMP = 8
    TARGET_ERROR = 9
    UPDATING = 10


class UHPEChipInfo:
    """Chip information container"""
    def __init__(self, data: Dict[str, Any]):
        self.id = data.get('id', 'unknown')
        self.name = data.get('name', 'Unknown')
        self.manufacturer = data.get('manufacturer', 'Unknown')
        self.chip_type = data.get('type', 'Unknown')
        self.size_bytes = data.get('size_bytes', 0)
        self.page_size = data.get('page_size', 0)
        self.sector_size = data.get('sector_size', 0)
        self.vcc_min = data.get('vcc_min_mv', 3300)
        self.vcc_max = data.get('vcc_max_mv', 3300)
        self.protocol = data.get('protocol', Protocol.SPI)
        
    def __str__(self):
        return f"{self.name} ({self.manufacturer}) - {self.size_bytes / 1024 / 1024:.1f}MB"


class UHPEDevice:
    """Main UHPEngine device class"""
    
    def __init__(self, port: Optional[str] = None, timeout: float = 5.0):
        """
        Initialize UHPEngine device connection.
        
        Args:
            port: Serial port path (e.g., '/dev/ttyUSB0'). 
                  If None, auto-detect.
            timeout: Communication timeout in seconds
        """
        self.logger = logging.getLogger(__name__)
        self._port = port
        self._timeout = timeout
        self._connected = False
        self._serial = None
        self._chip_info: Optional[UHPEChipInfo] = None
        self._supported_chips: Dict[str, UHPEChipInfo] = {}
        
    def connect(self) -> bool:
        """
        Connect to the UHPEngine device.
        
        Returns:
            True if connected successfully
        """
        if self._connected:
            return True
            
        try:
            import serial
        except ImportError:
            raise UHPError("pyserial library required: pip install pyserial")
            
        if self._port is None:
            self._port = self._auto_detect_port()
            
        if self._port is None:
            raise UHPError("No UHPEngine device found")
            
        try:
            self._serial = serial.Serial(
                port=self._port,
                baudrate=115200,
                timeout=self._timeout,
                bytesize=serial.EIGHTBITS,
                parity=serial.PARITY_NONE,
                stopbits=serial.STOPBITS_ONE
            )
            self._connected = True
            self.logger.info(f"Connected to UHPEngine on {self._port}")
            
            # Get device info
            info = self.get_status()
            self.logger.info(f"Device status: {info}")
            
            return True
            
        except serial.SerialException as e:
            raise UHPError(f"Failed to connect: {e}")
            
    def disconnect(self):
        """Disconnect from the device"""
        if self._serial and self._serial.is_open:
            self._serial.close()
        self._connected = False
        self.logger.info("Disconnected")
        
    def _auto_detect_port(self) -> Optional[str]:
        """Auto-detect UHPEngine serial port"""
        import serial.tools.list_ports
        
        ports = serial.tools.list_ports.comports()
        for port in ports:
            # Look for common USB-UART chips
            if any(vid in port.hwid.upper() for vid in ['CH340', 'CP210', 'FTDI', 'USB']):
                self.logger.info(f"Found potential device: {port.device}")
                return port.device
        return None
        
    def _send_command(self, cmd: int, params: bytes = b'') -> bytes:
        """Send command and receive response"""
        if not self._connected:
            raise UHPError("Not connected")
            
        # Build packet
        packet = bytes([cmd]) + params
        length = len(packet)
        packet = bytes([length & 0xFF, (length >> 8) & 0xFF]) + packet
        
        self._serial.write(packet)
        response = self._serial.read(64)
        
        return response
        
    def get_status(self) -> Dict[str, Any]:
        """
        Get system status.
        
        Returns:
            Dictionary with status information
        """
        response = self._send_command(0xF0)
        
        if len(response) < 16:
            return {'error': 'Invalid response'}
            
        return {
            'status': SystemStatus(response[0]),
            'vcc_mv': struct.unpack('<H', response[2:4])[0],
            'current_ma': struct.unpack('<H', response[4:6])[0],
            'temperature_c': struct.unpack('<h', response[6:8])[0],
            'safety_ok': bool(response[8]),
            'rp2350_connected': bool(response[9]),
            'uptime_seconds': struct.unpack('<I', response[10:14])[0],
        }
        
    def set_voltage(self, voltage_mv: int) -> bool:
        """
        Set target voltage.
        
        Args:
            voltage_mv: Target voltage in millivolts
            
        Returns:
            True if successful
        """
        if not (1200 <= voltage_mv <= 5500):
            raise UHPError(f"Invalid voltage: {voltage_mv} mV")
            
        response = self._send_command(0x05, struct.pack('<H', voltage_mv))
        return response[0] == 0
        
    def detect_chip(self) -> Optional[UHPEChipInfo]:
        """
        Auto-detect connected chip.
        
        Returns:
            ChipInfo object or None if not detected
        """
        response = self._send_command(0x10)
        
        if len(response) < 4 or response[0] != 0:
            return None
            
        jedec_id = struct.unpack('<I', response[1:5])[0]
        
        # Look up in database
        chip = self._find_chip_by_jedec(jedec_id)
        self._chip_info = chip
        return chip
        
    def _find_chip_by_jedec(self, jedec_id: int) -> Optional[UHPEChipInfo]:
        """Find chip in database by JEDEC ID"""
        # Simplified - would load from actual database
        chip_db = {
            0xEF4018: {'id': 'w25q128', 'name': 'W25Q128JVSIQ', 
                       'manufacturer': 'Winbond', 'size_bytes': 16*1024*1024},
            0xEF3018: {'id': 'w25q64', 'name': 'W25Q64JVSIQ',
                       'manufacturer': 'Winbond', 'size_bytes': 8*1024*1024},
        }
        
        info = chip_db.get(jedec_id)
        if info:
            return UHPEChipInfo(info)
        return None
        
    def read_flash(self, address: int, length: int) -> bytes:
        """
        Read data from flash memory.
        
        Args:
            address: Start address
            length: Number of bytes to read
            
        Returns:
            Read data
        """
        if not self._connected:
            raise UHPError("Not connected")
            
        # Build read command
        params = struct.pack('<II', address, length)
        response = self._send_command(0x20, params)
        
        if response[0] != 0:
            raise UHPError(f"Read failed: {UHPErrors(-response[0]).name}")
            
        data_len = struct.unpack('<I', response[1:5])[0]
        return response[5:5+data_len]
        
    def write_flash(self, address: int, data: bytes) -> bool:
        """
        Write data to flash memory.
        
        Args:
            address: Start address
            data: Data to write
            
        Returns:
            True if successful
        """
        if not self._connected:
            raise UHPError("Not connected")
            
        params = struct.pack('<II', address, len(data)) + data
        response = self._send_command(0x21, params)
        
        return response[0] == 0
        
    def erase_flash(self, address: int, length: int, mode: str = 'sector') -> bool:
        """
        Erase flash memory.
        
        Args:
            address: Start address
            length: Number of bytes to erase
            mode: Erase mode ('sector', 'block', 'chip')
            
        Returns:
            True if successful
        """
        if not self._connected:
            raise UHPError("Not connected")
            
        mode_map = {'sector': 0, 'block': 1, 'chip': 2}
        mode_code = mode_map.get(mode, 0)
        
        params = struct.pack('<III', address, length, mode_code)
        response = self._send_command(0x22, params)
        
        return response[0] == 0
        
    def verify_flash(self, address: int, expected: bytes) -> Tuple[bool, int]:
        """
        Verify flash content.
        
        Args:
            address: Start address
            expected: Expected data
            
        Returns:
            Tuple of (success, error_count)
        """
        if not self._connected:
            raise UHPError("Not connected")
            
        params = struct.pack('<II', address, len(expected)) + expected
        response = self._send_command(0x23, params)
        
        if response[0] != 0:
            return False, 0
            
        error_count = struct.unpack('<I', response[1:5])[0]
        return error_count == 0, error_count
        
    def spi_transfer(self, data: bytes, freq: int = 1000000) -> bytes:
        """
        Perform SPI transfer.
        
        Args:
            data: Data to send
            freq: Clock frequency in Hz
            
        Returns:
            Received data
        """
        if not self._connected:
            raise UHPError("Not connected")
            
        params = struct.pack('<IB', freq & 0xFFFFFFFF, 0) + data  # mode 0
        response = self._send_command(0x30, params)
        
        if response[0] != 0:
            raise UHPError(f"SPI transfer failed")
            
        data_len = struct.unpack('<I', response[1:5])[0]
        return response[5:5+data_len]
        
    def i2c_write(self, address: int, data: bytes) -> bool:
        """Write to I2C device"""
        if not self._connected:
            raise UHPError("Not connected")
            
        params = struct.pack('<BB', address, len(data)) + data
        response = self._send_command(0x31, params)
        
        return response[0] == 0
        
    def i2c_read(self, address: int, length: int) -> bytes:
        """Read from I2C device"""
        if not self._connected:
            raise UHPError("Not connected")
            
        params = struct.pack('<BB', address, length)
        response = self._send_command(0x32, params)
        
        if response[0] != 0:
            raise UHPError(f"I2C read failed")
            
        return response[1:1+length]
        
    def swd_connect(self) -> bool:
        """Connect to target via SWD"""
        if not self._connected:
            raise UHPError("Not connected")
            
        response = self._send_command(0x40)
        return response[0] == 0
        
    def swd_read_reg(self, reg: int) -> int:
        """Read ARM debug register via SWD"""
        if not self._connected:
            raise UHPError("Not connected")
            
        response = self._send_command(0x41, bytes([reg]))
        
        if response[0] != 0:
            raise UHPError(f"SWD read failed")
            
        return struct.unpack('<I', response[1:5])[0]
        
    def swd_write_reg(self, reg: int, value: int) -> bool:
        """Write ARM debug register via SWD"""
        if not self._connected:
            raise UHPError("Not connected")
            
        params = bytes([reg]) + struct.pack('<I', value)
        response = self._send_command(0x42, params)
        
        return response[0] == 0
        
    def swd_halt(self) -> bool:
        """Halt target CPU"""
        if not self._connected:
            raise UHPError("Not connected")
            
        response = self._send_command(0x43)
        return response[0] == 0
        
    def swd_resume(self) -> bool:
        """Resume target CPU"""
        if not self._connected:
            raise UHPError("Not connected")
            
        response = self._send_command(0x44)
        return response[0] == 0
        
    def swd_read_memory(self, address: int, length: int) -> bytes:
        """Read target memory via SWD"""
        if not self._connected:
            raise UHPError("Not connected")
            
        params = struct.pack('<II', address, length)
        response = self._send_command(0x45, params)
        
        if response[0] != 0:
            raise UHPError(f"Memory read failed")
            
        data_len = struct.unpack('<I', response[1:5])[0]
        return response[5:5+data_len]
        
    def swd_write_memory(self, address: int, data: bytes) -> bool:
        """Write target memory via SWD"""
        if not self._connected:
            raise UHPError("Not connected")
            
        params = struct.pack('<II', address, len(data)) + data
        response = self._send_command(0x46, params)
        
        return response[0] == 0
        
    def reset(self) -> bool:
        """Reset the device"""
        if not self._connected:
            raise UHPError("Not connected")
            
        response = self._send_command(0xFF)
        self._connected = False
        return True
        
    def __enter__(self):
        """Context manager entry"""
        self.connect()
        return self
        
    def __exit__(self, exc_type, exc_val, exc_tb):
        """Context manager exit"""
        self.disconnect()
        
    def __del__(self):
        """Destructor"""
        self.disconnect()


def list_devices() -> List[str]:
    """List available UHPEngine devices"""
    import serial.tools.list_ports
    
    devices = []
    ports = serial.tools.list_ports.comports()
    
    for port in ports:
        if any(vid in port.hwid.upper() for vid in ['CH340', 'CP210', 'FTDI', 'USB']):
            devices.append(port.device)
            
    return devices


# Convenience functions
def auto_connect(timeout: float = 5.0) -> UHPEDevice:
    """Auto-detect and connect to first available device"""
    device = UHPEDevice(timeout=timeout)
    device.connect()
    return device
