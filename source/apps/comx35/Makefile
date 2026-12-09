include ../../environment/system.make
APPNAME = comx35
#
#		The CDP1802 debugger (F6) : 1 includes it, anything else (or leaving it out) does not.
#
CPU_DEBUGGER = 1
include $(BUILDENVDIR)pico.$(OS).make
#
#		Remake app/rom.c from documents/comx.rom
#
rom:
	python3 scripts/makerom.py ../../../documents/comx.rom app/rom.c
