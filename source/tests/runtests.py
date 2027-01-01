#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      runtests.py
#       Purpose :   Tests the COMX-35 emulator built for the PC.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       runtests.py [group ...]             All of them, or some
#
#       cpu         The CDP1802's instructions (shared/parts/1802/test)
#       start       The title, and BASIC, on a PAL COMX and an NTSC one ; the frame's timing
#       display     A character changed by a machine code program, the colours, the display off
#       storage     PSAVE, PLOAD, DSAVE and DLOAD with a name ; each type of .comx ; errors
#       sound       TONE's pitch, and the noise
#       control     control.py, with the emulator on the PC
#       programs    Every program in disks, if there are any : each loads, and runs
#
#       It runs as fast as it can, for a number of frames, so the results are the same each time. It needs the
#       ROM, in build/roms/comx-35.
#
# *******************************************************************************************

import argparse,os,socket,struct,subprocess,sys,tempfile,time,wave
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT,"source")
EMULATOR = os.path.join(ROOT,"build","comx35" + (".exe" if os.name == "nt" else ""))
ROMS = os.path.join(ROOT,"build","roms")
DISKS = os.path.join(ROOT,"disks")

class Results:
    def __init__(self):
        self.lines,self.failures = [],0

    def Check(self,name,ok,detail = ""):
        self.lines.append("{0} {1}{2}".format("PASS" if ok else "FAIL",name,"" if ok or not detail else " : " + str(detail)))
        self.failures += 0 if ok else 1

def Storage(directory):                                                         # It has the ROM in it
    if not os.path.exists(os.path.join(directory,"systems","roms","comx-35")):
        os.makedirs(os.path.join(directory,"systems","roms"),exist_ok = True)
        os.makedirs(os.path.join(directory,"software","comx-35"),exist_ok = True)
        os.symlink(os.path.join(ROMS,"comx-35"),os.path.join(directory,"systems","roms","comx-35"))
    return directory

class Machine:                                                                  # What -dump saved
    def __init__(self,data):
        self.ram,self.page,self.chars = data[:0x8000],data[0x8000:0x8400],data[0x8400:0x8C00]
        self.r = struct.unpack("<16H",data[0x8C00:0x8C20])

    def Rows(self):                                                             # Text, a row of 40 characters at a time from page memory
        return ["".join(chr(c & 0x7F) if 32 <= (c & 0x7F) < 127 else " " for c in self.page[i:i+40]).rstrip() for i in range(0,960,40)]

    def Text(self):
        return "\n".join(self.Rows())

def Run(where,frames,*options):
    dump = os.path.join(where,"dump{0}.bin".format(abs(hash((frames,options)))))
    subprocess.run([EMULATOR,"-headless","-storage",Storage(where),"-speed","0","-frames",str(frames),"-dump",dump] + list(options),
                   stdout = subprocess.PIPE,stderr = subprocess.STDOUT,timeout = 120)
    with open(dump,"rb") as f: data = f.read()
    os.remove(dump)
    return Machine(data)

def Picture(name):                                                              # A PPM's pixel(x,y) -> (r,g,b)
    with open(name,"rb") as f: data = f.read()
    header = b"P6\n1280 720\n255\n"
    assert data.startswith(header)
    return lambda x,y: tuple(data[len(header) + (y * 1280 + x) * 3:][:3])

def Comx(kind,words,data):
    return bytes([kind]) + b"COMX" + b"".join(struct.pack(">H",w) for w in words) + data

# *******************************************************************************************

def TestCPU(r):
    result = subprocess.run(["make","-s","-C",os.path.join(SOURCE,"shared","parts","1802","test")],stdout = subprocess.PIPE,stderr = subprocess.STDOUT)
    report = result.stdout.decode(errors = "replace").strip()
    r.Check("CDP1802 : " + report.split("\n")[-1],result.returncode == 0,report)

def TestStart(r):
    with tempfile.TemporaryDirectory() as tmp:
        for option,height in (("-pal",9),("-ntsc",8)):
            shot = os.path.join(tmp,"shot.ppm")
            Run(tmp,300,option,"-screenshot",shot)
            pixel = Picture(shot)
            colours = { pixel(x,y) for y in range(200,460,3) for x in range(160,1120,4) }
            r.Check(option + " : the title, in colours",len(colours) >= 5,colours)
            m = Run(tmp,300,option,"-type","PRINT 6*7\\nPRINT PEEK(@7FF)\\n","-screenshot",shot)
            r.Check(option + " : BASIC starts","BASIC V1.01" in m.Text() and "READY" in m.Text(),m.Text())
            r.Check(option + " : PRINT 6*7","42" in m.Rows(),m.Text())
            row = m.Rows().index("42");pixel = Picture(shot)                    # The 4 is there, height lines to a row
            top = (240 - height * 24) // 2 + row * height
            lit = [any(pixel(160 + x * 4 + 1,(top + y) * 3 + 1) != (0,0,0) for x in range(12)) for y in range(height)]
            r.Check(option + " : the picture has it, where it should be",sum(lit) >= 6,lit)
        m = Run(tmp,700,"-type","10 A=A+1\\n20 GOTO 10\\nRUN\\n")
        r.Check("a program runs until it is stopped",m.Text().count("READY") == 1,m.Text())

BOX = bytes.fromhex("E37123F800B7F881A7E765F8FBB7F8C0A766F8FBBFF8C0AFF8415FF8F4BFF800AF"       # Interrupts off, CMEM on, PMA $3C0
                    "F83F5F1F8FFB093A21"                                        # 9 lines of $3F to $F400
                    "F800B7F880A765E37023D5")                                   # CMEM off, interrupts on, return

def TestDisplay(r):
    with tempfile.TemporaryDirectory() as tmp:
        with open(os.path.join(tmp,"box.bin"),"wb") as f: f.write(BOX)
        shot = os.path.join(tmp,"shot.ppm")
        m = Run(tmp,400,"-bin","box.bin,5000","-call","5000","-screenshot",shot)
        r.Check("a character's shape changed by machine code",m.chars[0x410:0x419] == b"\x3F" * 9,m.chars[0x410:0x419].hex())
        r.Check("and the others weren't",m.chars[0x420:0x429] != b"\x3F" * 9)
        for colour,rgb in ((1,"black"),(8,"white")):
            m = Run(tmp,400,"-type","SCREEN({0})\\n".format(colour),"-screenshot",shot)
            pixel = Picture(shot)
            r.Check("SCREEN({0}) : the border is {1}".format(colour,rgb),pixel(145,360) == ((0,0,0) if colour == 1 else (255,255,255)),pixel(145,360))
        r.Check("nothing is drawn beside the border",pixel(100,360) == (0,0,0))

def TestStorage(r):
    with tempfile.TemporaryDirectory() as tmp:
        m = Run(tmp,900,"-type","10 PRINT \"ONE\"+\"TWO\"\\n20 A(3)=7\\nPSAVE \"PROG\"\\nNEW\\nPLOAD \"prog\"\\nRUN\\n")
        name = os.path.join(tmp,"software","comx-35","PROG.comx")                                 # (Its own directory is there.)
        r.Check("PSAVE makes a .comx",os.path.exists(name),m.Text())
        if not os.path.exists(name): return
        with open(name,"rb") as f: data = f.read()
        r.Check("PSAVE : type 2, for $440C",data[:7] == b"\x02COMX\x44\x0C",data[:16].hex())
        r.Check("PLOAD brings it back, and it runs","ONETWO" in m.Rows() or "ONE" in m.Text().split("RUN")[-1],m.Text())
        m = Run(tmp,900,"-load","PROG","-run")
        r.Check("-load and -run","READY" in m.Text() and ":RUN" in m.Text(),m.Text())
        words = struct.unpack(">5H",data[5:15])
        with open(os.path.join(tmp,"rel.comx"),"wb") as f: f.write(Comx(6,[w - 0x4400 for w in words],data[15:]))
        a,b = Run(tmp,500,"-load","PROG"),Run(tmp,500,"-load","rel")
        r.Check("type 6 loads as type 2 does",a.ram[0x400:words[1] - 0x4000] == b.ram[0x400:words[1] - 0x4000] == data[15:])
        with open(os.path.join(tmp,"code.comx"),"wb") as f: f.write(Comx(1,[0x5000,0x5000 + len(BOX),0x5000],BOX))
        m = Run(tmp,400,"-load","code","-run")
        r.Check("type 1 is loaded and called",m.chars[0x410:0x419] == b"\x3F" * 9)
        m = Run(tmp,900,"-type","DIM A(5)\\nA(3)=1234\\nDSAVE \"DATA\"\\nA(3)=1\\nDLOAD \"DATA\"\\nPRINT A(3)\\n")
        r.Check("DSAVE makes a .comx",os.path.exists(os.path.join(tmp,"software","comx-35","DATA.comx")),m.Text())
        r.Check("DLOAD brings the arrays back","1234" in m.Rows(),m.Text())
        m = Run(tmp,900,"-type","PLOAD \"NOTHERE\"\\nDLOAD \"PROG\"\\n")
        r.Check("PLOAD of nothing : error 57","57" in m.Text(),m.Text())
        r.Check("DLOAD of a program : error 58","58" in m.Text(),m.Text())
        os.makedirs(os.path.join(tmp,"software","comx-35"),exist_ok = True);os.rename(name,os.path.join(tmp,"software","comx-35","Another One.COMX"))
        m = Run(tmp,900,"-type","PLOAD \"another one\"\\nLIST\\n")
        r.Check("PLOAD looks in the comx-35 folder","ONE" in m.Text().split("LIST")[-1],m.Text())

def Pitch(name):                                                                # Hz, from the rising edges of the loudest second
    with wave.open(name) as w:
        rate,samples = w.getframerate(),struct.unpack("<{0}h".format(w.getnframes()),w.readframes(w.getnframes()))
    loud = [abs(s) > 1000 for s in samples]
    if True not in loud: return 0,0
    start = len(samples) - rate
    part = samples[start:]
    edges = [i for i in range(1,len(part)) if part[i - 1] <= 0 < part[i]]
    return (len(edges) - 1) * rate / (edges[-1] - edges[0]) if len(edges) > 2 else 0,max(part)

def TestSound(r):
    with tempfile.TemporaryDirectory() as tmp:
        name = os.path.join(tmp,"sound.wav")
        # OUT 4 with R7 = $4F1F : range 1, divider $4F, amplitude 15 : 5626000 / (2 * 256 * 80) = 137.4Hz
        for word,option,clock in ((0x4F1F,"-pal",5626000),(0x4F1F,"-ntsc",5670000),(0x1F3F,"-pal",5626000)):
            code = bytes([0xF8,word >> 8,0xB7,0xF8,word & 255,0xA7,0xE7,0x64,0xE2,0xD5])
            with open(os.path.join(tmp,"tone.bin"),"wb") as f: f.write(code)
            Run(tmp,500,option,"-bin","tone.bin,5000","-call","5000","-wav",name)
            wanted = clock / (2 * (512 >> ((word >> 4) & 7)) * (((word >> 8) & 127) + 1))
            pitch,level = Pitch(name)
            r.Check("tone {0:04X} {1} : {2:.1f}Hz".format(word,option,wanted),abs(pitch - wanted) < wanted * 0.005,pitch)
            r.Check("tone : as loud as it should be",level == 15000,level)
        Run(tmp,300,"-wav",name)                                                # The title plays a tune
        with wave.open(name) as w:
            samples = struct.unpack("<{0}h".format(w.getnframes()),w.readframes(w.getnframes()))
            r.Check("the .wav is as long as the frames",abs(len(samples) / w.getframerate() - 300 * 312 * 360 / 5626000) < 0.05,len(samples))
        r.Check("the title is heard",max(samples) > 1000)

def TestControl(r):
    with tempfile.TemporaryDirectory() as tmp:
        with socket.socket() as s:
            s.bind(("localhost",0));port = s.getsockname()[1]
        emulator = subprocess.Popen([EMULATOR,"-headless","-storage",Storage(tmp),"-control",str(port)],stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
        def Control(*words):
            return subprocess.run([sys.executable,os.path.join(SOURCE,"scripts","control.py"),"--port","tcp:localhost:" + str(port)] + list(words),
                                  check = True,stdout = subprocess.PIPE,stderr = subprocess.STDOUT,timeout = 90).stdout.decode()
        try:
            time.sleep(1)
            Control("type","PRINT 6*7\\n");Control("ready")
            r.Check("control : type, screen","\n42" in Control("screen"),Control("screen"))
            Control("poke","5000","12","34")
            r.Check("control : poke, peek","12 34" in Control("peek","5000","2"))
            r.Check("control : memory, a character's shape",Control("peek","real","20410","9").split()[1:10] != ["00"] * 9)
            Control("pause");Control("regs","r7=1234","d=56")
            regs = Control("regs");r.Check("control : regs","R7=1234" in regs and "D=56" in regs,regs)
            r.Check("control : vis","OUT3=" in Control("vis"))
            before = int(Control("status").split(",")[1].split()[0]);Control("run","50")
            after = int(Control("status").split(",")[1].split()[0])
            r.Check("control : run 50 frames",after - before == 50,after - before)
            Control("key","print");r.Check("menu : Print Screen opens it","Load and run a program" in Control("menu"),Control("menu"))
            Control("key","esc");r.Check("menu : Escape closes it","shut" in Control("menu"))
            shot = os.path.join(tmp,"shot.ppm");Control("shot",shot)
            r.Check("control : shot",len({ Picture(shot)(x,y) for x in range(160,700,4) for y in range(40,300,3) }) > 1)
            Control("resume")
            r.Check("control : television ntsc",Control("television","ntsc").strip() == "ntsc")
            with open(os.path.join(tmp,"local.comx"),"wb") as f: f.write(Comx(1,[0x5000,0x5000 + len(BOX),0x5000],BOX))
            Control("put",os.path.join(tmp,"local.comx"),"software/comx-35/")
            Control("start","software/comx-35/local.comx");time.sleep(1);Control("ready")
            r.Check("control : start",Control("peek","real","20410","9").split()[1:10] == ["3F"] * 9,Control("peek","real","20410","9"))
        except subprocess.CalledProcessError as e:
            r.Check("control : " + " ".join(e.cmd[4:]),False,e.stdout.decode())
        finally:
            emulator.kill();emulator.wait()

def TestPrograms(r):
    names = sorted(n for n in os.listdir(DISKS) if n.lower().endswith(".comx")) if os.path.isdir(DISKS) else []
    if not names:
        r.lines.append("SKIP programs : there are none in disks")
        return
    with tempfile.TemporaryDirectory() as tmp:
        Storage(tmp)
        for name in names: os.symlink(os.path.join(DISKS,name),os.path.join(tmp,"software","comx-35",name))
        def One(name):
            with open(os.path.join(DISKS,name),"rb") as f: head = f.read(5)
            if head[1:] != b"COMX" or head[0] not in (1,2): return None
            text = Run(tmp,900,"-load",name,"-run").Text()
            return name if "ERR CODE" in text.replace("ERR CODE 62","") else ""     # (62 : it wants a card in the expansion box.)
        with ThreadPoolExecutor(4) as pool: results = list(pool.map(One,names))
    bad = [n for n in results if n]
    r.Check("{0} programs start, with no error from BASIC".format(len([n for n in results if n is not None])),not bad,bad)

GROUPS = { "cpu":TestCPU,"start":TestStart,"display":TestDisplay,"storage":TestStorage,"sound":TestSound,"control":TestControl,"programs":TestPrograms }

def Main():
    parser = argparse.ArgumentParser(description = "Tests the COMX-35 emulator built for the PC.")
    parser.add_argument("group",nargs = "*",help = " ".join(GROUPS))
    args = parser.parse_args()
    if not os.path.isdir(os.path.join(ROMS,"comx-35")):
        print("The ROM isn't in build/roms/comx-35 : see documents/roms.md")
        return 1
    failures = 0
    def One(name):
        r = Results()
        try: GROUPS[name](r)
        except Exception as e: r.Check(name,False,repr(e))
        return r
    with ThreadPoolExecutor(4) as pool:
        for r in pool.map(One,args.group or list(GROUPS)):
            print("\n".join(r.lines),flush = True)
            failures += r.failures
    print("{0} failed".format(failures) if failures else "All passed")
    return 1 if failures else 0

if __name__ == "__main__": sys.exit(Main())
