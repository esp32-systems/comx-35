# USB Interface

## Required Modules 

- Common module

## Purpose

This module is the low level interface to the USB sub system. It has three main components.

### HID Interface

HID Devices (Keyboard, Mice and other Generics, primarily game pads) are tracked, and their 'reports' - status updates are converted to a common format.

Other programs or modules can access these to (say) see what keys are pressed by installing a listener which receives those status updates.

### USB Key Interface

The system provides a stable (apparently !) interface to a USB key plugged into the board. On initialisation, this can take time to 'settle' so it is possible to initialise it in such a way that it waits for the USB Key to become available.

The key is accessed via the FATFS interface. Normally this is not used, but it can be if you want full access.

There is no support (at present) for multiple USB keys or SD Cards.

### File I/O Wrapper

A standardised I/O wrapper is provided which gives much of the functionality required to access files on the USB key. This hides the rather messy FATFS interface in something simpler. Fatfs is hidden, so any code using the wrapper does not need to include FATFS headers. You can add that header if you wish, and access it using the full power of FATFS.

## Further Modules

The keyboard module (keyboard.md) and the HID module (hid.md) provide a higher level interface to the HID hardware

- converting USB Keyboard packets to ASCII (US layout) and key states
- tracking mouse positions and button presses
- providing a standardised game pad interface, (with a keyboard alternative)

## Important

If using the USB and HSTX system together, USB has to be initialised first. 

## Usage Notes

The file usb_manager.h is the main include file, the source in the usb subdirectory and the example CMake should compile with nothing other than the standard SDK.

Note that files from FATFS are copies into these working directories. So sue me.

### USB Functions

There is an initialisation method, and an update method. The update method needs to be called periodically to check for mounts and unmounts and similar. The file I/O functionality does not need this tick to be called while the I/O is taking place (e.g. ListDirectory in main.c)

USBIsFileSystemAvailable checks if File I/O can take place .... there is no guarantee you have a key plugged in.

USBInstallHandler installs a function that takes a pointer to a USBReport structure , and any reports are translated to this format and sent to it. In main.c there is a handler "_ReportHandler" which simply dumps the contents of the report, and it is installed in main()

Handlers can 'consume' the report, otherwise it is passed on to all the handlers defined, in the order they are defined, or they can leave it for another handler to process.

USBWaitForDevices waits until the devices plugged in have been set up : at least 2 seconds after initialisation, until something has mounted if a device is connected, then 2 seconds with no mounts or unmounts (8 seconds at most). With the display running this is about 6 seconds with a keyboard and a USB key.

USBDevicesSettled returns true if the devices have been set up as USBWaitForDevices waits for, or the USB has not been started, so there is nothing to wait for.

USBDeviceChanges returns a count of the devices mounted and unmounted, so a change in it means something has been plugged in or taken out.

These matter when using PSRAM : setting up a USB device disturbs it (writes in progress can get bits set, more so at higher PSRAM clocks), so don't rely on PSRAM contents until USBWaitForDevices has returned, or after USBDeviceChanges changes.

#### Keyboard Report

The keyboard report packs the USB standard into 8 bytes ; the first byte is the modifiers (Shift etc.) the second is reserved, and the third onwards are the standard USB data, the USB keycodes of keys that are currently depressed (up to 6). 

#### Mouse Report

The mouse report is 9 bytes long. The first 3 pairs of bytes are the adjustment for x and y position and the wheel, in low/high order. These are *offsets*, not positions. So if you want to know where the cursor is you'll have to add these values to a position.

The last 3 bytes (offset 6-8) are one byte per button (left, middle, right) which is $00 if it is up and $FF if it is down.

#### Generic Report

This covers everything else, but is primarily game pads here.  It sends the data straight from the report. This is the only report that fills in VID and PID which allows you to directly identify the vendor and product, so you know where the data is coming from and thus how to interpret it. 

Unfortunately there appears to be no standard for Gamepads.

### File I/O functions

Hopefully these are largely self explanatory - handles are now 32 bit signed integers, and the only structure used is that which returns information on a file or directory. Each I/O function returns a negative number for an error and a zero or positive number for a successful result.

There are simple examples in main.c

One change is there is no concept of the "current working directory" ; this must be managed by the developer. All file names and directory names are absolute.

## Revision

Written by Paul Robson, last revised 10 August 2025.








## Test

source/apps/testusb reads the USB key's root directory and shows it in TEXT1 (40 x 24), directories first then files, sorted by name, with their sizes. Space shows the next page if there are more than fit, R reads it again (after changing the key, say). The list also goes to the serial port. In the runtime it lists source/runtime/storage.
