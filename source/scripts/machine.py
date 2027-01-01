#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Jupiter Ace in control.py.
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

from control import *

NAME = "the Jupiter Ace"
GREETING = "ACECONTROL"
ROMS = "jupiter-ace"
HAS = "tape start try turbo sound network profile regs load type joy"
FRAME_RATE = 50   # Or 60, for typing's time
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF" ]
FLAGS = ("AF","SZ5H3PNC")
JOYSTICK = { "left":1,"right":2,"up":4,"down":8,"fire":16,"fire2":32 }
START_DIRECTORY = "/software/jupiter-ace"

@Command("reset [ram]","turn it off and on, perhaps with 3, 19, 35 or 51 K",words = (0,1))
def ResetCommand(link,storage,words,args):
    if len(words) > 1 or (words and words[0] not in ("3","19","35","51")): raise ControlError("reset [3 | 19 | 35 | 51]")
    link.Command("RESET",*[ "{0:X}".format(int(w) // 16) for w in words ])
