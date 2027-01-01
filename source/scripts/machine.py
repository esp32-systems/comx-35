#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the COMX-35 in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

import time
from control import *

NAME = "the COMX-35"
GREETING = "COMXCONTROL"
ROMS = "comx-35"
HAS = "try sound regs load type joy screen menu"
FRAME_RATE = 50
PARTS = [("CDP1802","the CPU"),("Video","making the picture"),("Others","the sound and the keyboard")]
REGISTERS = ["R{0:X}".format(i) for i in range(16)] + ["D","DF","P","X","T","IE","Q","EF"]
JOYSTICK = { "up":0x01,"down":0x02,"left":0x04,"right":0x08,"fire":0x10 }
PLAYERS = {}
JOYSTICK_WORD = "JOY"
START_DIRECTORY = "/software/comx-35"
LOAD_AT = None
TYPING = None
MEMORIES = { "real":("MEMREAD","MEMWRITE","whatever the CPU sees : 1xxxx the page memory, 2xxxx the character memory") }

ALIASES.update({ "memory":"peek real" }) # Old words for them

def ScreenText(reply):                                                          # SCREEN's rows
    columns,rows,text = reply.split()
    columns,text = int(columns,16),bytes.fromhex(text)
    return ["".join(chr(c) if 32 <= c < 127 else "~" for c in text[r * columns:(r + 1) * columns]).rstrip() for r in range(int(rows,16))]

TELEVISIONS = ["pal","ntsc"]                                                    # TELEVISION's
def WaitReady(link,timeout = 60):                                               # Until all is typed, and BASIC waits for a line
    end = time.time() + timeout
    while link.Command("STATUS").split()[4:] != ["1"]:                          # (It has fewer while it waits for its ROMs.)
        if time.time() > end:
            raise ControlError("BASIC isn't ready")
        time.sleep(0.05)

def ScreenLines(link):
    return ScreenText(link.Command("SCREEN"))

@Command("start <file>","run a program that is on the storage","media",(1,1))
def Start(link,storage,words,args):
    link.Command("LOAD",Name(words[0]),1,timeout = 60)

@Command("television [pal|ntsc]","show which it is, or change it",words = (0,1))
def TelevisionCommand(link,storage,words,args):
    if words and words[0] not in TELEVISIONS: raise ControlError("It can be pal or ntsc")
    print(TELEVISIONS[int(link.Command("TELEVISION",*([TELEVISIONS.index(words[0])] if words else [])),16)])

@Command("ready","wait until all is typed, and BASIC is at its prompt")
def ReadyCommand(link,storage,words,args):
    WaitReady(link,args.timeout)

@Command("reset [cold]","reset the COMX-35 ; cold clears the memory",words = (0,1))
def ResetCommand(link,storage,words,args):
    link.Command("RESET",*(["1"] if words else []))

@Command("vis","what was last sent to the video and sound chips (OUT 3-7)")
def VisCommand(link,storage,words,args):
    print("  ".join("OUT{0}={1}".format(i + 3,v) for i,v in enumerate(link.Command("VIS").split())))
