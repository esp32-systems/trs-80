#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Tests the whole machine : it types, and looks at what is on the screen.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       run.py [word ...]       Only the tests whose names have one of the words
#
#       It needs build/trs80 and the ROMs. Its disks and tapes are its own, in a temporary directory.
#
# *******************************************************************************************
# *******************************************************************************************

import os,shutil,subprocess,sys,tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE,"..","..","..","build","trs80")
BASIC = r'10 FOR I=1 TO 3\n20 PRINT "HELLO";I*11\n30 NEXT I\n'
MODELS = { "4":["-model","4"],"III":["-model","3"],"I":["-model","1"],"I later":["-model","1","-basic","later"],
           "I Level I":["-model","1","-basic","level1"] }
TESTS = []

def Test(name):
    def _Add(function): TESTS.append((name,function));return function
    return _Add

class Machine:
    def __init__(self,directory,model):
        self.storage = directory
        self.options = MODELS[model]

    def Path(self,name):
        return os.path.join(self.storage,name)

    def Run(self,frames,*options):                                                  # The text on the screen, when it has done
        screen = self.Path("screen.txt")
        subprocess.run([ PROGRAM,"-storage",self.storage,"-headless","-speed","0","-frames",str(frames),"-text",screen,
                         "-screenshot",self.Path("screen.ppm") ] + self.options + list(options),
                       stdout = subprocess.DEVNULL,timeout = 60,check = True)
        with open(screen) as f: return f.read()

def Expect(text,*wanted):
    at = 0
    for w in wanted:
        found = text.find(w,at)
        if found < 0: raise AssertionError("no '" + w + "' in\n" + text.rstrip())
        at = found + len(w)

for model in MODELS:
    @Test("model " + model + " BASIC")
    def _(directory,model = model):
        Expect(Machine(directory,model).Run(700,"-type",r"PRINT 6*7\n"),"READY","PRINT 6*7"," 42","READY")

def TapeTest(model,speed,before = "",save = 'CSAVE"A"'):
    @Test("tape {0} {1}".format(model,speed))
    def _(directory):
        m = Machine(directory,model)
        m.Run(9000,"-type",BASIC + before + save + r"\n")
        with open(m.Path("tape1.cas"),"rb") as f: tape = f.read()
        leader = 0x55 if speed == 1500 else 0
        if tape[50] != leader: raise AssertionError("its leader is {0:02X}".format(tape[50]))
        Expect(m.Run(9000,"-load",m.Path("tape1.cas")),"CLOAD","READY","RUN","HELLO 11","HELLO 22","HELLO 33","READY")

TapeTest("4",1500)
TapeTest("4",500,r"POKE 16913,0\n")
TapeTest("III",1500)
TapeTest("III",500,r"POKE 16913,0\n")
TapeTest("I",500)
TapeTest("I later",500)
TapeTest("I Level I",250,"","CSAVE")

# *******************************************************************************************
#
#                                   Programs, and tapes of them
#
# *******************************************************************************************

HELLO = bytes([ 0xF3,0x21,0x0E,0x70,0x11,0x00,0x3C,0x01,0x09,0x00,0xED,0xB0,0x18,0xFE ]) + b"MACHINE  " # Copies it to the screen

def Program(blocks,start):                                                          # A /CMD file
    data = b"\x05\x04TEST"
    for address,block in blocks:
        for i in range(0,len(block),256):
            part = block[i:i+256]
            data += bytes([ 1,(len(part) + 2) & 255,(address + i) & 255,(address + i) >> 8 ]) + part
    return data + bytes([ 2,2,start & 255,start >> 8 ])

def Write(path,data):
    with open(path,"wb") as f: f.write(data)

def Read(path):
    with open(path,"rb") as f: return f.read()

for model in ("4","III","I"):
    @Test("program " + model)
    def _(directory,model = model):
        m = Machine(directory,model)
        Write(m.Path("hello.cmd"),Program([ (0x7000,HELLO) ],0x7000))
        Expect(m.Run(700,"-load",m.Path("hello.cmd")),"MACHINE")

    @Test("machine code tape " + model)
    def _(directory,model = model):
        m = Machine(directory,model)
        block = bytes([ len(HELLO),0x00,0x70 ]) + HELLO
        check = (0x70 + sum(HELLO)) & 255
        Write(m.Path("hello.cas"),bytes(255) + b"\xA5\x55HELLO \x3C" + block + bytes([ check,0x78,0x00,0x70 ]) + bytes(4))
        Expect(m.Run(5000,"-load",m.Path("hello.cas")),"MACHINE")

def ClockTest(model,rate,setting = b""):                                            # How many interrupts are there in ten seconds ?
    @Test("clock {0} {1}".format(model,rate))
    def _(directory):
        m = Machine(directory,model)
        acknowledge = b"\x3A\xE0\x37" if model == "I" else b"\xDB\xEC\x00"
        start = b"\xF3\x3E\xC3\x32\x12\x40\x21\x40\x70\x22\x13\x40\x3E\x04\xD3\xE0" + setting + b"\xFB\x18\xFE"
        handler = b"\xF5\xE5" + acknowledge + b"\x2A\x00\x71\x23\x22\x00\x71\xE1\xF1\xFB\xC9"
        Write(m.Path("a.cmd"),Program([ (0x7000,start.ljust(0x40,b"\0") + handler),(0x7100,b"\0\0") ],0x7000))
        counts = []
        for frames in (700,1300):
            m.Run(frames,"-load",m.Path("a.cmd"),"-dump",m.Path("dump"))
            d = Read(m.Path("dump"));counts.append(d[0x7100] | d[0x7101] << 8)
        if abs(counts[1] - counts[0] - rate * 10) > 1: raise AssertionError("{0} in 10 seconds".format(counts[1] - counts[0]))

ClockTest("4",30);ClockTest("4",60,b"\x3E\x40\xD3\xEC");ClockTest("III",30);ClockTest("I",40)

# *******************************************************************************************
#
#                                             Disks
#
# *******************************************************************************************

def CRC(data):
    crc = 0xFFFF
    for d in data:
        crc ^= d << 8
        for _ in range(8): crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return bytes([ crc >> 8,crc & 255 ])

def Sectors(data,isDouble):                                                         # What is on a track : { number : (track, data) }
    found,i,number,track = {},0,None,None
    before = 3 if isDouble else 0
    while i < len(data) - 8:
        isMark = data[i:i+3] == b"\xA1\xA1\xA1" if isDouble else data[i-2:i] == b"\0\0"
        p = i + before
        if isMark and data[p] == 0xFE and CRC(data[i:p+7]) == b"\0\0": track,number,i = data[p+1],data[p+3],p + 6
        elif isMark and number is not None and data[p] in (0xFB,0xFA,0xF8) and CRC(data[i:p+259]) == b"\0\0":
            found[number] = (track,data[p+1:p+257]);number = None;i = p + 258
        i += 1
    return found

def TrackDMK(file,track,side,isDouble):                                             # By its own table too
    length = file[2] | file[3] << 8
    sides = 1 if file[4] & 0x10 else 2
    raw = file[16 + (track * sides + side) * length:][:length]
    for i in range(0,128,2):
        at = raw[i] | raw[i + 1] << 8
        if at == 0: break
        if (at & 0x8000 != 0) != isDouble or raw[at & 0x3FFF] != 0xFE: raise AssertionError("its table is wrong")
    data = raw[128:] if isDouble else raw[128::2]
    return Sectors(data,isDouble),i // 2

def Layout(track,side,first,isDouble):                                              # As a program writes it : F5 is a mark, and F7 the CRC
    if isDouble: start,zeros,mark,fill,middle,after,count,total = 40,12,b"\xF5\xF5\xF5",0x4E,22,24,18,6400
    else: start,zeros,mark,fill,middle,after,count,total = 14,6,b"",0xFF,11,12,10,3200
    data = bytes([ fill ]) * start
    for n in range(count):
        data += bytes(zeros) + mark + bytes([ 0xFE,track,side,first + n,1,0xF7 ]) + bytes([ fill ]) * middle
        data += bytes(zeros) + mark + b"\xFB" + b"\xE5" * 256 + b"\xF7" + bytes([ fill ]) * after
    return data + bytes([ fill ]) * (total - len(data))

def Assemble(directory,name,**values):
    source,binary = os.path.join(directory,"a.asm"),os.path.join(directory,"a.bin")
    with open(os.path.join(HERE,name)) as f: text = f.read()
    with open(source,"w") as f: f.write("".join("{0}: equ {1}\n".format(k,v) for k,v in values.items()) + text)
    subprocess.run([ "z80asm",source,"-o",binary ],check = True)
    return Read(binary)

def EmptyDMK(tracks,sides,length = 0x1900): return bytes([ 0,tracks,length & 255,length >> 8,0 if sides == 2 else 0x10 ]) + bytes(11 + tracks * sides * length)

def EmptyJV3(): return b"\xFF\xFF\xFC" * 2901 + b"\xFF"

def JV1(tracks,boot = b""):
    data = b"".join(b"\xE5" * 256 for t in range(tracks) for s in range(10))
    return boot.ljust(256,b"\0") + data[256:]

def DiskProgram(directory,model,track,side,isDouble,isFormat,first,isWrite = False):
    code = Assemble(directory,"disk.asm",model1 = 1 if model == "I" else 0,format = 1 if isFormat else 0,writing = 1 if isFormat or isWrite else 0,
                    select = 2 | ((8 if model == "I" else 16) if side else 0),density = 0x80 if isDouble else 0,track = track,first = first)
    return Program([ (0x5200,code),(0x6000,Layout(track,side,first,isDouble)) ],0x5200)

def DiskTest(model,kind,isDouble,side):
    @Test("disk {0} {1} {2} side {3}".format(model,kind,"double" if isDouble else "single",side))
    def _(directory):
        m = Machine(directory,model)
        Write(m.Path("disk.dsk"),EmptyDMK(40,2) if kind == "DMK" else EmptyJV3())
        for isFormat in (True,False):                                               # Then again from the file, only reading
            Write(m.Path("a.cmd"),DiskProgram(directory,model,5,side,isDouble,isFormat,1))
            Expect(m.Run(2500,"-1","/disk.dsk","-load",m.Path("a.cmd")),"00 00 00 Y00 Y." if isFormat else "00 Y00 Y.")
        file = Read(m.Path("disk.dsk"))
        count = 18 if isDouble else 10
        if kind == "DMK":
            sectors,ids = TrackDMK(file,5,side,isDouble)
            good = ids == count and len(sectors) == count and sectors[1] == (5,bytes(range(256))) and sectors[2] == (5,b"\xE5" * 256)
        else:
            good = [ file[i * 3] for i in range(count + 1) ] == [ 5 ] * count + [ 255 ] and len(file) == 8704 + count * 256
            good = good and file[2] == (0x80 if isDouble else 0) | (0x10 if side else 0) and file[8704:8960] == bytes(range(256))
        if not good: raise AssertionError("the file is wrong")

if shutil.which("z80asm"):
    for model in ("4","III"):
        DiskTest(model,"DMK",True,0);DiskTest(model,"DMK",True,1);DiskTest(model,"DMK",False,0)
    DiskTest("4","JV3",True,0);DiskTest("4","JV3",False,0)
    DiskTest("I","DMK",False,0);DiskTest("I","DMK",False,1);DiskTest("I","JV3",False,0)
    @Test("disk I JV1 single")
    def _(directory):
        m = Machine(directory,"I")
        Write(m.Path("a.dsk"),JV1(35))
        Write(m.Path("a.cmd"),DiskProgram(directory,"I",17,0,False,False,3,True))   # Its directory : the status has the mark, and it is written as others are.
        Expect(m.Run(2500,"-1","/a.dsk","-load",m.Path("a.cmd")),"00 00 Y20 Y.")
        if Read(m.Path("a.dsk")) != JV1(35)[:173 * 256] + bytes(range(256)) + JV1(35)[174 * 256:]: raise AssertionError("the file is wrong")

    for half,where,page in (("upper",0x5200,0x20),("lower",0x9000,0x60)):
        @Test("memory 4 " + half)
        def _(directory,where = where,page = page):
            m = Machine(directory,"4")
            Write(m.Path("a.cmd"),Program([ (where,Assemble(directory,"memory.asm",where = where,page = page)) ],where))
            Expect(m.Run(700,"-load",m.Path("a.cmd")),"YYYYYYY.")

else: print("Some tests need z80asm")

def Boot(at):                                                                       # A sector that says so
    code = bytes([ 0xF3,0x21,0x0E,at >> 8,0x11,0x00,0x3C,0x01,0x0B,0x00,0xED,0xB0,0x18,0xFE ])
    return (code + b"IT STARTED.").ljust(256,b"\0")

@Test("boot I JV1")
def _(directory):
    m = Machine(directory,"I")
    Write(m.Path("a.dsk"),JV1(35,Boot(0x4200)))
    Expect(m.Run(600,"-load",m.Path("a.dsk")),"IT STARTED.")

for model in ("4","III"):
    @Test("boot " + model + " JV3")
    def _(directory,model = model):
        m = Machine(directory,model)
        headers = b"".join(bytes([ 0,1 + s,0x80 ]) for s in range(18))
        Write(m.Path("a.dsk"),headers + EmptyJV3()[len(headers):] + Boot(0x4300) + bytes(17 * 256))
        Expect(m.Run(600,"-load",m.Path("a.dsk")),"IT STARTED.")

def main():
    failed = done = 0
    for name,function in TESTS:
        if len(sys.argv) > 1 and not any(w in name for w in sys.argv[1:]): continue
        with tempfile.TemporaryDirectory() as directory:
            try: function(directory);result = "ok"
            except (AssertionError,OSError,subprocess.SubprocessError) as e: result = "WRONG : " + str(e);failed += 1
        done += 1
        print("{0:32}{1}".format(name,result),flush = True)
    print("{0} done, {1} wrong".format(done,failed))
    sys.exit(1 if failed else 0)

if __name__ == "__main__": main()
