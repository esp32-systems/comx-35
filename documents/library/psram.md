# PSRAM Hardware Interface

## Required Modules 

- Common module

## Purpose

This is a low level interface model, which abstracts the set up of PSRAM. This is only tested on the RP2350PC board, though as the initialisation code comes from the Adafruit library, it may run on others.

## Further Modules

- A module allowing proper allocation of memory


## Usage Notes

PSRInitialise sets everything up ; there are two helper function PSRGetMemoryAddress() and PSRGetMemorySize() which return the physical address and byte size respectively.

PSRUpdateTiming() resets the timing for the system clock ; the DVI driver calls it when it changes the clock.

PSRInitialise() can be called before or after the USB and keyboard modules are started. It must be called before core 1 is started (e.g. before DVIInitialise()), as nothing can run from flash while it talks to the PSRAM chip directly. It only sets up the PSRAM ; the flash timing is left as the SDK set it.

## Known Fault : USB Devices Corrupt The PSRAM

While a USB device is being set up (enumerated), the PSRAM can be corrupted. Running the Pugputer project's 6309 emulator (testcpu) with its memory in PSRAM, this showed up as the 6309 program going wrong (restarting, or stopping) and, when the emulator's own code was being read from flash, the RP2350 crashing with wild jumps.

### What happens

Measured on the RP2350PC with a keyboard and a USB key plugged in, by writing and checking 16K of PSRAM over and over (uncached) from boot :

- There is a single event, about 1.04 seconds after the USB host is started, before any device has mounted (during enumeration). It is at the same time, to within a few microseconds, every run, and moves with the USB start : start the USB 3 seconds later and it happens 3 seconds later.
- For a few hundred microseconds, PSRAM writes in progress are stored wrongly. Bits are only ever set, never cleared (e.g. $9E377C75 written, $FFF77F77 stored), and the wrong value is still there when read again, so it is what is in the chip, not a bad read.
- It depends on the PSRAM clock. With the system clock at 252MHz : clock divider 2 (126MHz), about 3000 bad words ; divider 3 (84MHz), about 450 ; divider 4 (63MHz), none. At the 150MHz boot clock there are none.
- It makes no difference whether the code runs from flash or RAM, the core voltage (1.10V, 1.20V or 1.30V), or the drive strength of the QSPI pads (12mA).
- Without USB, the PSRAM is fine : millions of checks with no errors, with or without DVI. Once the devices are set up it is fine too : PSRAM is only disturbed while one is being set up.

### Why

The cause has not been proved, but it is most likely electrical. Setting up a device is when it is powered up and starts drawing current (a USB key in particular), and the surge disturbs the supply or the signals to the PSRAM for a moment. Bits being set, rather than cleared or garbled, and the fault going away when the PSRAM is clocked more slowly, both point to a signal integrity problem on the QSPI lines rather than a software one. Nothing in the code touches the PSRAM, the QMI or the XIP registers at that time, and no RP2350 erratum covers it. Plugging in only a keyboard, or using a powered hub, would show whether the USB key's start up current is the cause.

### Working round it

- Wait for the devices to be set up before putting anything in PSRAM. Call USBWaitForDevices(). (The COMX emulator does not use PSRAM.)
- Check USBDeviceChanges() while running. If it changes, a device has been plugged in or taken out, and the PSRAM may be corrupt. The change is seen when the device mounts, which is after the damage is done, so this can only report it, not prevent it.
- Running the PSRAM at divider 4 avoided it in the test, at the cost of speed, but this has not been proved to be safe.

(Pugputer's testcpu did the first two, stopping with an error screen if the devices changed.)

## Example

source/apps/testpsram checks the PSRAM works. It tests the data lines, the address lines, byte and half word writes, then fills all of it with a pattern and its inverse and checks them, both through the cache and not (at XIP_NOCACHE_NOALLOC_BASE). It does this once at the boot clock, then starts DVI, which raises the clock, and repeats it for ever at that speed. The results and speeds go to the serial port. On the RP2350PC at 252MHz it gets about 38MB/s writing and 32MB/s reading uncached.


## Revision

Written by Paul Robson, last revised 6 December 2026.







