# Keyboard Module

## Required Modules 

- common
- usb

## Purpose

Turns the USB keyboard into a stream of characters and the state of each key, using the US layout.

## Usage Notes

KBDInitialise() starts the keyboard, and the USB and common modules if they are not already started. It can be called more than once. COMUpdate() needs to be called regularly, as it does the key repeat.

Only the main block of the keyboard is decoded : the letters, the numbers, the punctuation keys, Space, Return, Backspace, Tab and Escape. The function keys, cursor keys, the keypad and the editing keys (Insert, Delete, Home etc.) give nothing. Caps Lock is not supported. The ISO keyboards' extra key (beside the left SHIFT) and the "non-US #" key are both \ and | , as on a US keyboard.

### The character stream

KBDGetKey() returns the next character typed, or 0 if there is none ; KBDIsKeyAvailable() is true if there is one. Characters are 7 bit ASCII, from the US layout, shifted if SHIFT is down. Return is 13, Backspace 8, Tab 9 and Escape 27 (KBD_RETURN, KBD_BACKSPACE, KBD_TAB, KBD_ESCAPE). With CTRL down, the letters and [ \ ] give control codes (CTRL+A is 1, CTRL+[ is 27). ALT does not change the character.

A key held down repeats, after 500ms, every 70ms. The queue holds 63 characters ; any more are lost.

### Key state

KBDIsKeyDown(key) is true if a key is held down. Keys are known by the character they give without SHIFT : 'a' (or 'A'), '1', ';', ' ', KBD_RETURN and so on. All the SHIFT, CTRL and ALT keys, left and right, are the one key KBD_MODIFIER. The GUI (Windows) keys are not included.

KBDIsUSBKeyDown(code) is true if the key with that USB code is down, for any key, the modifiers being $E0-$E7 (usb_keycodes.h). The debugger uses it for the function keys, and the COMX emulator for every key (it decides itself what each key does).

KBDUSBToCharacter(code,shift) gives the character a key in the main block gives (US layout), with or without SHIFT, 0 if none.

### Reset

On the board, CTRL + ALT + ALT GR (left CTRL, left ALT, right ALT) reboots, as on an Amiga. The runtime does not do this.

## Revision

Written by Paul Robson, last revised 9 December 2026.
