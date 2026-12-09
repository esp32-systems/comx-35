# HID Module

## Required Modules

- common
- usb
- keyboard

## Purpose

The gamepad, given a simple interface. (The mouse has been removed : the COMX-35 has none.)

## Usage Notes

HIDInitialise() starts the gamepad, and the keyboard (KBDInitialise()).

Gamepads can be read using HIDReadGamepad() which returns a gamepad structure, or NULL if there is no such player. This takes one parameter, the player number (indexed from zero) : there is only player 0.

The structure's known field is false until a gamepad has sent a report : until then it is centred with nothing pressed. (The Pugputer version emulated it with the WASD and KMIJ keys ; that has been removed, as the COMX needs every key.)

The gamepad is the same format as a Super Nintendo, e.g. a D-Pad (dx, dy : -1, 0 or 1) and 4 buttons in a diamond arrangement (a, b, x, y).

On the board, support only exists for the Olimex sold gamepad (a Super Nintendo form with a USB connector) which is device 081F:E401. It is not difficult to add other devices and there is a 'packet sniffer' available to view what Generic HID devices are doing. Uncommenting the monitoring line in HIDProcessGenericReport in gamepad/generic.c will show changes in the packet in response to button/pad changes over the serial port.

In the runtime, the first gamepad SDL finds (any it knows) is used : its D-pad or left stick, and its four face buttons, are sent as that pad's reports (runtime/source/usb/gamepad.c). Gamepads can be plugged in and out while it runs.

The COMX uses it as its joystick (apps/comx35/app/joystick.c).

## Revision

Written by Paul Robson, last revised 9 December 2026.
