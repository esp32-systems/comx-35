# Tests

```
make -C source/comx35 emulator
python3 source/tests/runtests.py
```

It needs the ROM, in `build/roms/comx-35`. All of it takes about 25 seconds. A group's name after it runs only that.

| Group | |
| --- | --- |
| `cpu` | Every instruction of the CDP1802 (`source/components/cpu1802/test`) |
| `start` | The title, and BASIC, PAL and NTSC |
| `display` | A character changed by machine code, the colours, the border |
| `storage` | `PSAVE`, `PLOAD`, `DSAVE` and `DLOAD`, each type of `.comx`, and errors |
| `sound` | The tone's pitch and level, and the title's tune |
| `control` | `control.py` and the menu |
| `programs` | Every program in `disks`, if there are any |

To see that a change has altered nothing, run every program before and after, and compare the files :

```
build/comx35 -headless -storage disks -load <program> -run -speed 0 -frames 1500 -screenshot 1.ppm -dump 1.mem -wav 1.wav
```

It is the same every time.
