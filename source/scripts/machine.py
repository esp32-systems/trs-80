#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the TRS-80 in control.py.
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

NAME = "the TRS-80"
GREETING = "TRS80CONTROL"
ROMS = "trs-80"
HAS = "turbo sound network profile regs load type joy"
FRAME_RATE = 60
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF" ]
FLAGS = ("AF","SZ5H3PNC")
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"fire":16 }
PLAYERS = {}
DRIVES = { "0":"0","1":"1","2":"2","3":"3","tape":"4" }
MODELS = { "4":["0"],"3":["1"],"1":["2","0"],"1later":["2","1"],"1level1":["2","2"] }

@Command("reset [4 | 3 | 1 | 1later | 1level1]","turn it off and on, perhaps as another model",words = (0,1))
def ResetCommand(link,storage,words,args):
    if words and words[0] not in MODELS: raise ControlError("reset [" + " | ".join(MODELS) + "]")
    link.Command("RESET",*(MODELS[words[0]] if words else []))

@Command("resetkey","press the reset button","input")
def ResetkeyCommand(link,storage,words,args):
    link.Command("RESETKEY")

@Command("rewind","put the tape back to its start","media")
def RewindCommand(link,storage,words,args):
    link.Command("REWIND")

@Command("program <name>","load a /CMD file that is on the storage, and start it","media",words = (1,1))
def ProgramCommand(link,storage,words,args):
    link.Command("PROGRAM",Name(words[0]))
