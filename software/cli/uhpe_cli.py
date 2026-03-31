#!/usr/bin/env python3
"""
UHPEngine CLI Tool
Command-line interface for UHPEngine Universal Hardware Programmer
"""

import sys
import argparse
import logging
import os
import json
from pathlib import Path

# Add parent directory to path for imports
sys.path.insert(0, str(Path(__file__).parent.parent / 'python'))

from uhpe import (
    UHPEDevice, UHPError, auto_connect, list_devices,
    PinMode, Voltage, SystemStatus
)

# Color codes for terminal output
class Colors:
    RED = '\033[91m'
    GREEN = '\033[92m'
    YELLOW = '\033[93m'
    BLUE = '\033[94m'
    MAGENTA = '\033[95m'
    CYAN = '\033[96m'
    WHITE = '\033[97m'
    BOLD = '\033[1m'
    RESET = '\033[0m'

def color(text: str, c: str) -> str:
    """Colorize text"""
    return f"{c}{text}{Colors.RESET}"

def print_banner():
    """Print startup banner"""
    print(color("""
    ╔═══════════════════════════════════════════════════════════════╗
    ║                                                               ║
    ║   ██╗  ██╗ █████╗ ██████╗ ███████╗    UHPEngine CLI       ║
    ║   ██║ ██╔╝██╔══██╗██╔══██╗██╔════╝    Universal Hardware  ║
    ║   █████╔╝ ███████║██████╔╝███████╗    Programmer Engine   ║
    ║   ██╔═██╗ ██╔══██║██╔══██╗╚════██║                       ║
    ║   ██║  ██╗██║  ██║██║  ██║███████║                       ║
    ║   ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝                       ║
    ║                                                               ║
    ╚═══════════════════════════════════════════════════════════════╝
    """, Colors.CYAN))

def cmd_status(args):
    """Get system status"""
    with auto_connect() as dev:
        status = dev.get_status()
        
        print(f"\n{Colors.BOLD}System Status:{Colors.RESET}")
        print(f"  Status: {status['status'].name}")
        print(f"  VCC: {status['vcc_mv']} mV")
        print(f"  Current: {status['current_ma']} mA")
        print(f"  Temperature: {status['temperature_c']} °C")
        print(f"  Safety: {'OK' if status['safety_ok'] else color('FAULT', Colors.RED)}")
        print(f"  RP2350: {'Connected' if status['rp2350_connected'] else color('Disconnected', Colors.RED)}")
        print(f"  Uptime: {status['uptime_seconds']} seconds")

def cmd_detect(args):
    """Detect connected chip"""
    with auto_connect() as dev:
        print("Detecting chip...")
        chip = dev.detect_chip()
        
        if chip:
            print(f"\n{Colors.GREEN}Chip Detected:{Colors.RESET}")
            print(f"  Name: {chip.name}")
            print(f"  Manufacturer: {chip.manufacturer}")
            print(f"  Type: {chip.chip_type}")
            print(f"  Size: {chip.size_bytes / 1024 / 1024:.1f} MB")
            print(f"  Voltage: {chip.vcc_min}-{chip.vcc_max} mV")
        else:
            print(color("No chip detected", Colors.YELLOW))

def cmd_read(args):
    """Read flash memory"""
    with auto_connect() as dev:
        address = args.address
        length = args.length
        
        print(f"Reading {length} bytes from 0x{address:08X}...")
        
        data = dev.read_flash(address, length)
        
        if args.output:
            with open(args.output, 'wb') as f:
                f.write(data)
            print(f"{Colors.GREEN}Data saved to {args.output}{Colors.RESET}")
        else:
            # Hex dump
            for i in range(0, len(data), 16):
                hex_str = ' '.join(f'{b:02X}' for b in data[i:i+16])
                ascii_str = ''.join(chr(b) if 32 <= b < 127 else '.' for b in data[i:i+16])
                print(f"0x{i:08X}: {hex_str:<48} |{ascii_str}|")

def cmd_write(args):
    """Write flash memory"""
    with auto_connect() as dev:
        if not os.path.exists(args.file):
            print(color(f"File not found: {args.file}", Colors.RED))
            return 1
            
        with open(args.file, 'rb') as f:
            data = f.read()
            
        address = args.address or 0
        
        print(f"Writing {len(data)} bytes to 0x{address:08X}...")
        
        if dev.write_flash(address, data):
            print(color("Write successful", Colors.GREEN))
        else:
            print(color("Write failed", Colors.RED))
            return 1
            
        # Verify if requested
        if args.verify:
            print("Verifying...")
            success, errors = dev.verify_flash(address, data)
            if success:
                print(color("Verification passed", Colors.GREEN))
            else:
                print(color(f"Verification failed: {errors} errors", Colors.RED))
                return 1
                
    return 0

def cmd_erase(args):
    """Erase flash memory"""
    with auto_connect() as dev:
        address = args.address
        length = args.length
        
        mode = args.mode
        print(f"Erasing {mode} at 0x{address:08X}...")
        
        if dev.erase_flash(address, length, mode):
            print(color("Erase successful", Colors.GREEN))
        else:
            print(color("Erase failed", Colors.RED))
            return 1
    return 0

def cmd_voltage(args):
    """Set target voltage"""
    with auto_connect() as dev:
        voltage = args.voltage
        
        if voltage < 1200 or voltage > 5500:
            print(color("Voltage must be between 1200 and 5500 mV", Colors.RED))
            return 1
            
        if dev.set_voltage(voltage):
            print(color(f"Voltage set to {voltage} mV", Colors.GREEN))
        else:
            print(color("Failed to set voltage", Colors.RED))
            return 1
    return 0

def cmd_spi(args):
    """SPI transfer"""
    with auto_connect() as dev:
        # Read input file or use hex string
        if args.file and os.path.exists(args.file):
            with open(args.file, 'rb') as f:
                data = f.read()
        else:
            hex_str = args.data.replace(':', '').replace(' ', '')
            data = bytes.fromhex(hex_str) if hex_str else b'\x00'
            
        freq = args.frequency or 1000000
        
        print(f"SPI Transfer: {len(data)} bytes at {freq} Hz")
        print(f"Send: {data.hex(':')}")
        
        response = dev.spi_transfer(data, freq)
        
        print(f"Recv: {response.hex(':')}")
    return 0

def cmd_i2c(args):
    """I2C operations"""
    with auto_connect() as dev:
        address = args.address
        
        if args.read:
            length = args.length or 1
            print(f"I2C Read from 0x{address:02X}, {length} bytes...")
            data = dev.i2c_read(address, length)
            print(f"Recv: {data.hex(':')}")
        else:
            if not args.data:
                print(color("No data provided", Colors.RED))
                return 1
            hex_str = args.data.replace(':', '').replace(' ', '')
            data = bytes.fromhex(hex_str)
            print(f"I2C Write to 0x{address:02X}: {data.hex(':')}")
            if dev.i2c_write(address, data):
                print(color("Write successful", Colors.GREEN))
            else:
                print(color("Write failed", Colors.RED))
                return 1
    return 0

def cmd_debug(args):
    """ARM debug operations"""
    with auto_connect() as dev:
        if args.connect:
            print("Connecting via SWD...")
            if dev.swd_connect():
                print(color("Connected", Colors.GREEN))
            else:
                print(color("Connection failed", Colors.RED))
                return 1
                
        if args.halt:
            print("Halting CPU...")
            if dev.swd_halt():
                print(color("CPU halted", Colors.GREEN))
            else:
                print(color("Failed", Colors.RED))
                return 1
                
        if args.resume:
            print("Resuming CPU...")
            if dev.swd_resume():
                print(color("CPU resumed", Colors.GREEN))
            else:
                print(color("Failed", Colors.RED))
                return 1
                
        if args.reg is not None:
            value = dev.swd_read_reg(args.reg)
            print(f"REG[{args.reg}] = 0x{value:08X}")
            
        if args.mem_read:
            addr = args.mem_read
            length = args.length or 64
            print(f"Reading {length} bytes from 0x{addr:08X}...")
            data = dev.swd_read_memory(addr, length)
            for i in range(0, len(data), 16):
                hex_str = ' '.join(f'{b:02X}' for b in data[i:i+16])
                print(f"0x{addr+i:08X}: {hex_str}")
                
        if args.mem_write:
            addr = args.mem_write
            if not args.data:
                print(color("No data provided", Colors.RED))
                return 1
            hex_str = args.data.replace(':', '').replace(' ', '')
            data = bytes.fromhex(hex_str)
            print(f"Writing {len(data)} bytes to 0x{addr:08X}...")
            if dev.swd_write_memory(addr, data):
                print(color("Write successful", Colors.GREEN))
            else:
                print(color("Write failed", Colors.RED))
                return 1
    return 0

def cmd_list(args):
    """List available devices"""
    devices = list_devices()
    
    if devices:
        print(f"\n{Colors.BOLD}Available UHPEngine devices:{Colors.RESET}")
        for i, dev in enumerate(devices):
            print(f"  {i+1}. {dev}")
    else:
        print(color("No UHPEngine devices found", Colors.YELLOW))
        
    return 0

def main():
    """Main entry point"""
    parser = argparse.ArgumentParser(
        description='UHPEngine CLI - Universal Hardware Programmer',
        formatter_class=argparse.RawDescriptionHelpFormatter
    )
    
    parser.add_argument('-v', '--verbose', action='store_true',
                       help='Enable verbose output')
    parser.add_argument('-p', '--port', help='Serial port path')
    
    subparsers = parser.add_subparsers(title='commands', dest='command')
    
    # Status command
    status_parser = subparsers.add_parser('status', help='Get system status')
    status_parser.set_defaults(func=cmd_status)
    
    # Detect command
    detect_parser = subparsers.add_parser('detect', help='Detect connected chip')
    detect_parser.set_defaults(func=cmd_detect)
    
    # Read command
    read_parser = subparsers.add_parser('read', help='Read flash memory')
    read_parser.add_argument('address', type=lambda x: int(x, 0), help='Start address')
    read_parser.add_argument('length', type=int, help='Number of bytes')
    read_parser.add_argument('-o', '--output', help='Output file')
    read_parser.set_defaults(func=cmd_read)
    
    # Write command
    write_parser = subparsers.add_parser('write', help='Write flash memory')
    write_parser.add_argument('file', help='Input file')
    write_parser.add_argument('-a', '--address', type=lambda x: int(x, 0), default=0,
                            help='Start address')
    write_parser.add_argument('-v', '--verify', action='store_true',
                             help='Verify after write')
    write_parser.set_defaults(func=cmd_write)
    
    # Erase command
    erase_parser = subparsers.add_parser('erase', help='Erase flash memory')
    erase_parser.add_argument('address', type=lambda x: int(x, 0), help='Start address')
    erase_parser.add_argument('length', type=int, help='Number of bytes')
    erase_parser.add_argument('-m', '--mode', choices=['sector', 'block', 'chip'],
                            default='sector', help='Erase mode')
    erase_parser.set_defaults(func=cmd_erase)
    
    # Voltage command
    voltage_parser = subparsers.add_parser('voltage', help='Set target voltage')
    voltage_parser.add_argument('voltage', type=int, help='Voltage in mV (1200-5500)')
    voltage_parser.set_defaults(func=cmd_voltage)
    
    # SPI command
    spi_parser = subparsers.add_parser('spi', help='SPI transfer')
    spi_parser.add_argument('-d', '--data', help='Hex data to send')
    spi_parser.add_argument('-f', '--file', help='File to send')
    spi_parser.add_argument('-F', '--frequency', type=int, help='Clock frequency')
    spi_parser.set_defaults(func=cmd_spi)
    
    # I2C command
    i2c_parser = subparsers.add_parser('i2c', help='I2C operations')
    i2c_parser.add_argument('address', type=lambda x: int(x, 0),
                           help='I2C address')
    i2c_parser.add_argument('-r', '--read', action='store_true',
                           help='Read operation')
    i2c_parser.add_argument('-l', '--length', type=int, help='Read length')
    i2c_parser.add_argument('-d', '--data', help='Hex data to write')
    i2c_parser.set_defaults(func=cmd_i2c)
    
    # Debug command
    debug_parser = subparsers.add_parser('debug', help='ARM debug operations')
    debug_parser.add_argument('-c', '--connect', action='store_true',
                             help='Connect via SWD')
    debug_parser.add_argument('--halt', action='store_true', help='Halt CPU')
    debug_parser.add_argument('--resume', action='store_true', help='Resume CPU')
    debug_parser.add_argument('-r', '--reg', type=int, help='Read register')
    debug_parser.add_argument('--mem-read', type=lambda x: int(x, 0),
                            help='Read memory address')
    debug_parser.add_argument('--mem-write', type=lambda x: int(x, 0),
                            help='Write memory address')
    debug_parser.add_argument('-d', '--data', help='Hex data')
    debug_parser.add_argument('-l', '--length', type=int, default=64,
                            help='Memory read length')
    debug_parser.set_defaults(func=cmd_debug)
    
    # List command
    list_parser = subparsers.add_parser('list', help='List available devices')
    list_parser.set_defaults(func=cmd_list)
    
    args = parser.parse_args()
    
    # Configure logging
    if args.verbose:
        logging.basicConfig(level=logging.DEBUG)
    else:
        logging.basicConfig(level=logging.WARNING)
    
    # Print banner
    if sys.stdout.isatty():
        print_banner()
    
    # Handle no command
    if not hasattr(args, 'func'):
        parser.print_help()
        return 0
        
    # Execute command
    try:
        return args.func(args)
    except UHPError as e:
        print(color(f"Error: {e}", Colors.RED))
        return 1
    except KeyboardInterrupt:
        print(color("\nInterrupted", Colors.YELLOW))
        return 130
    except Exception as e:
        print(color(f"Unexpected error: {e}", Colors.RED))
        if args.verbose:
            import traceback
            traceback.print_exc()
        return 1

if __name__ == '__main__':
    sys.exit(main())
