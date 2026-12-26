# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Check the memory, the picture, the colour board, the sound, the keyboard, the joystick and tapes.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py      It needs nothing else, as the ROM is in the program. Machine code is put in snapshots (.ace), and the
#                           rest is typed.
#
# *******************************************************************************************
# *******************************************************************************************

import os,socket,struct,subprocess,sys,tempfile,time,wave

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE,"../../../build/ace")
sys.path.insert(0,os.path.join(HERE,"../../scripts"))
CLOCK = 3250000
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<44} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else why))

def Run(storage,frames,*options):
    dump,shot,sound = [ os.path.join(storage,n) for n in ("dump","shot","sound") ]
    subprocess.run([PROGRAM,"-storage",storage,"-headless","-speed","0","-frames",str(frames),"-dump",dump,"-screenshot",shot,"-samples",sound,*options],
                   check = True,stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
    data = open(shot,"rb").read()
    return open(dump,"rb").read(),data[data.index(b"255\n") + 4:],open(sound,"rb").read()

def Screen(dump): return [ bytes(c & 0x7F for c in dump[0x2400 + y * 32:][:32]).decode("latin1").replace("\0"," ").rstrip() for y in range(24) ]

def Hertz(sound,skip = 0.5):
    left = struct.unpack("<{0}h".format(len(sound) // 2),sound)[::2][int(skip * 48000):]
    middle = (max(left) + min(left)) / 2
    ups = [ i for i in range(1,len(left)) if left[i - 1] < middle <= left[i] ]
    return 48000 * (len(ups) - 1) / (ups[-1] - ups[0]) if len(ups) > 1 else 0

#
#       A snapshot that runs machine code at 4000, with its interrupts off.
#
def Snapshot(name,code,more = {}):
    memory = bytearray(0x10000)
    memory[0x4000:0x4000 + len(code)] = code
    for a,d in more.items(): memory[a:a + len(d)] = d
    memory[0x2080:0x2082] = struct.pack("<H",0x8000)
    for n,v in enumerate((0,0,0,0,0,0,0x7F00,0x4000,0,0,0,0,1,0,0,0,0)): memory[0x2100 + n * 4:0x2102 + n * 4] = struct.pack("<H",v)
    out = bytearray()
    for d in memory[0x2000:0x8000]: out += bytes([ 0xED,1,0xED ]) if d == 0xED else bytes([ d ])
    open(name,"wb").write(out + b"\xED\0")

def Shape(n): return ((n * 73) ^ (n >> 3) ^ (n >> 7)) & 0xFF

def LDA(n):         return [ 0x3E,n ]
def STORE(a):       return [ 0x32,a & 0xFF,a >> 8 ]
def LOAD(a):        return [ 0x3A,a & 0xFF,a >> 8 ]
def OUT(p):         return [ 0xD3,p ]
def IN(p):          return [ 0xDB,p ]
def POKE(a,n):      return LDA(n) + STORE(a)
def COPY(a,n):      return LOAD(a) + STORE(0x6000 + n)
HERE_FOR_EVER = [ 0x18,0xFE ]

def Memory(work):
    snap = os.path.join(work,"t.ace")
    code = POKE(0x2000,0x11) + COPY(0x2400,0) + POKE(0x2701,0x22) + COPY(0x2301,1)          # The picture's is in two places,
    code += POKE(0x3000,0x33) + COPY(0x3C00,2) + COPY(0x3400,3) + COPY(0x3800,4)            # the 1K in four,
    code += POKE(0x2800,0x44) + COPY(0x2800,5) + COPY(0x2C00,6)                             # and the shapes can't be read.
    code += POKE(0x0000,0x55) + COPY(0x0000,7) + POKE(0xC000,0x66) + COPY(0xC000,8)
    Snapshot(snap,bytes(code + HERE_FOR_EVER))
    dump = Run(work,5,"-start","/t.ace")[0]
    Check("Memory, and its copies",dump[0x6000:0x6009] == bytes([ 0x11,0x22,0x33,0x33,0x33,0xFF,0xFF,0xF3,0xFF ]),dump[0x6000:0x6009].hex())
    Check("The shapes were written",dump[0x2C00] == 0x44,hex(dump[0x2C00]))
    for ram,top in ((3,0x4000),(19,0x8000),(35,0xC000),(51,0)):
        dump = Run(work,150,"-ram",str(ram))[0]
        Check("FORTH finds {0}K".format(ram),struct.unpack("<H",dump[0x3C18:0x3C1A])[0] == top,dump[0x3C18:0x3C1A].hex())

def Times(work):
    snap = os.path.join(work,"t.ace")
    count = {}
    for page in (0x20,0x24,0x28,0x2C,0x3C):                                                 # How many frames 9000 reads take
        loop = [ 0x21,0,page,0x11,0,0,0x06,0,0x0E,4 ]                                       # B is 256, C is 4
        loop += [ 0x7E,0x10,0xFD,0x0D,0x20,0xFA ]                                           # LD A,(HL) ; DJNZ ; DEC C ; JR NZ
        loop += [ 0x7E,0x13,0x7A,0xFE,0x20,0x38,0xF9 ]                                      # then for the picture : LD A,(HL) ; INC DE ; until DE is 2000
        loop += [ 0x3E,1,0x32,0,0x60 ]
        Snapshot(snap,bytes(loop + HERE_FOR_EVER))
        for frames in range(4,40):
            if Run(work,frames,"-start","/t.ace")[0][0x6000] == 1: break
        count[page] = frames
    Check("The Z80 waits at 2400 and 2C00 only",count[0x20] == count[0x28] == count[0x3C] and count[0x24] == count[0x2C] > count[0x20] * 1.3,str(count))

def Picture(work):
    snap = os.path.join(work,"t.ace")
    cells = bytes((n * 7 + (n >> 5)) & 0xFF for n in range(768))
    shapes = bytes(Shape(n) for n in range(1024))
    for colour in (False,True):
        code,colours = [],[ 0x20 ] * 768
        if colour:                                                                          # Each character's colour is its address
            code = [ 0x21,0,0x24,0x11,0,0x50 ]                                              # LD HL,2400 ; LD DE,5000 (the characters)
            code += [ 0x7D,0xE6,0x77,0xF6,0x80,0x32,0,0x27,0x1A,0x77,0x23,0x13,0x7C,0xFE,0x27,0x20,0xEF ]
            colours = [ ((n & 7) << 4) | ((n >> 4) & 7) for n in range(768) ]
        Snapshot(snap,bytes(code + HERE_FOR_EVER),{ 0x2400:cells,0x2C00:shapes,0x5000:cells })
        picture = Run(work,20,"-start","/t.ace",*([ "-colour" ] if colour else []))[1]
        bad = 0
        for y in range(192):
            for x in range(256):
                at = (y >> 3) * 32 + (x >> 3)
                bit = (shapes[((cells[at] & 0x7F) << 3) | (y & 7)] >> (7 - (x & 7)) & 1) ^ (cells[at] >> 7)
                c = ((colours[at] >> 4) if bit else colours[at]) & 7
                rgb = bytes([ 255 * (c >> 1 & 1),255 * (c >> 2 & 1),255 * (c & 1) ]) if colour else bytes([ 255 * bit ] * 3)
                bad += picture[((72 + y * 3) * 1280 + 256 + x * 3) * 3:][:3] != rgb
        Check("The picture" + (", with the colour board" if colour else ""),bad == 0,"{0} pixels".format(bad))

def Sound(work):
    for m in (100,250,625):
        sound = Run(work,400,"-type","{0} 6000 beep\\n".format(m))[2]
        want = 1000000 / (8 * m)                                                            # As the manual says
        got = Hertz(sound,5.5)
        Check("{0} BEEP".format(m),abs(got - want) < want * 0.02,"{0:.1f}Hz, not {1:.1f}".format(got,want))
    snap = os.path.join(work,"t.ace")
    for select,data in ((221,223),(0xFD,0xFF)):
        code = []
        for reg,value in ((0,200),(1,1),(7,0x3E),(8,15)): code += LDA(reg) + OUT(select) + LDA(value) + OUT(data)
        code += LDA(0) + OUT(select) + IN(select if select == 221 else data) + STORE(0x6000)
        Snapshot(snap,bytes(code + HERE_FOR_EVER))
        dump,_,sound = Run(work,100,"-start","/t.ace")
        want = CLOCK / 2 / 16 / 456
        Check("The PSG at {0}".format(select),abs(Hertz(sound) - want) < want * 0.01 and dump[0x6000] == 200,"{0:.1f}Hz, not {1:.1f}".format(Hertz(sound),want))
        Check("and without it",Run(work,100,"-start","/t.ace","-nopsg")[0][0x6000] == 0xFF)

def Keyboard(work):
    text = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!@#$%^&*()_+-=[]{}|\\:;'<>,./?~\""
    screen = Screen(Run(work,1200,"-type",text)[0])
    Check("Typing every character","".join(screen).replace(" ","")[:len(text)] == text,"".join(screen))
    screen = Screen(Run(work,900,"-type",": sq dup * ;\\n12 sq .\\n1 2 + 3 = .\\nvlist\\n7 6 * .\\n")[0])
    Check("Some FORTH",any("sq . 144" in l for l in screen) or any(" 42" in l for l in screen),str(screen))

def Tapes(work):
    tape,made = os.path.join(work,"t.tap"),[]
    source = ": hello 42 emit 6 7 * . ;\\n: other hello hello ;\\nsave prog\\n9216 100 bsave scr\\nverify prog\\n"
    for how in ([],["-slow"]):
        open(tape,"wb").close()
        dump = Run(work,6000,"-tape","/t.tap","-type",source,*how)[0]
        made.append(open(tape,"rb").read())
    data,at,sizes = made[0],0,[]
    while at < len(data): n = struct.unpack("<H",data[at:at + 2])[0];sizes.append(n);at += n + 2
    Check("SAVE and BSAVE",len(sizes) == 4 and sizes[0] == sizes[2] == 26 and sizes[3] == 101 and data[2:13] == b"\0prog      ",str(sizes))
    Check("The same, as waves",[ len(m) for m in made ] == [ len(data) ] * 2 and made[1][:28 + sizes[1]] == data[:28 + sizes[1]],"{0} and {1} bytes".format(*map(len,made)))
    for name,options in (("at once",["-tape","/t.tap"]),("as waves",["-tape","/t.tap","-slow"]),("from a recording",["-tape","/t.wav"]),("from a noisy one",["-tape","/n.wav"])):
        if name == "from a recording": Recording(data,os.path.join(work,"t.wav"),False);Recording(data,os.path.join(work,"n.wav"),True)
        screen = Screen(Run(work,3500,*options,"-type","load prog\\nother\\n")[0])
        Check("LOAD " + name,any("*42 *42" in l for l in screen),str(screen[:6]))
    screen = Screen(Run(work,1500,"-tape","/t.tap","-type","load none\\n")[0])
    Check("What isn't there is an error",any("ERROR 10" in l for l in screen),str(screen[:6]))
    open(tape,"wb").write(data[:2 + 25] .replace(b"\x1a\0",b"\x19\0",1) + data[28:])       # A header without its check
    screen = Screen(Run(work,1500,"-start","/t.tap","-type","other\\n")[0])
    Check("A file without its checks, started",any("*42 *42" in l for l in screen),str(screen[:6]))

def Waiting(work):                                                                          # Waiting for SPACE isn't listening to a tape
    code = [ 0xFB,0x3E,0x7F,0xDB,0xFE,0x0F,0x38,0xF9 ]                                      # EI ; LD A,7F ; IN A,(FE) ; RRCA ; JR C
    snap = os.path.join(work,"t.ace");Snapshot(snap,bytes(code + HERE_FOR_EVER))
    Recording(struct.pack("<H",26) + bytes(26),os.path.join(work,"t.wav"),False)
    slow = [ 0xF3,0x06,0,0x10,0xFE ] + code[1:-1] + [ 0xF4 ]                                # As BEEP looks for BREAK
    for name,first,turns in (("nor does BEEP, which looks for BREAK",None,False),("Waiting for a key doesn't turn the tape",0xFB,False),("but a loader does",0xF3,True)):
        Snapshot(snap,bytes((slow if first is None else [ first ] + code[1:]) + HERE_FOR_EVER))
        with socket.socket() as s: s.bind(("127.0.0.1",0));port = str(s.getsockname()[1])
        p = subprocess.Popen([PROGRAM,"-storage",work,"-headless","-tape","/t.wav","-start","/t.ace","-control",port],stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
        try:
            time.sleep(1.5)
            import control
            answer = control.Link("tcp:127.0.0.1:" + port).Command("TAPE").split(" ")
            Check(name,(answer[1] == "1") == turns,str(answer))
        finally: p.terminate();p.wait()

def Recording(data,name,isNoisy):
    pulses,at,isHeader = [],0,True
    while at < len(data):
        n = struct.unpack("<H",data[at:at + 2])[0]
        pulses += [ CLOCK // 2 ] + [ 2011 ] * (8192 if isHeader else 1024) + [ 600,790 ]
        for d in bytes([ 0 if isHeader else 0xFF ]) + data[at + 2:at + 2 + n]:
            for b in range(8): pulses += [ 1588 if d & (0x80 >> b) else 798 ] * 2
        pulses.append(903)
        at += n + 2;isHeader = not isHeader
    samples,level,t,slow = bytearray(),1,0.0,0.0
    for p in pulses:
        t += p * 44100 / CLOCK
        for _ in range(int(t) - len(samples)):
            slow += (level - slow) * 0.03                                                   # A bad recorder loses the low sounds
            v = (level - slow * 0.8) * 60 + ((len(samples) * 7919) % 9 - 4) if isNoisy else level * 90
            samples.append(max(0,min(255,int(128 + v))))
        level = -level
    with wave.open(name,"wb") as w: w.setnchannels(1);w.setsampwidth(1);w.setframerate(44100);w.writeframes(bytes(samples) + bytes([ 128 ]) * 4410)

def Joystick(work):
    import control
    snap = os.path.join(work,"t.ace")
    code = LDA(7) + OUT(221) + LDA(0) + OUT(223) + LDA(15) + OUT(221)
    loop = IN(1) + STORE(0x6000) + IN(221) + STORE(0x6001)
    Snapshot(snap,bytes(code + loop + [ 0x18,(256 - len(loop) - 2) ]))
    with socket.socket() as s: s.bind(("127.0.0.1",0));port = str(s.getsockname()[1])
    p = subprocess.Popen([PROGRAM,"-storage",work,"-headless","-start","/t.ace","-control",port],stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
    try:
        time.sleep(1.5)
        link = control.Link("tcp:127.0.0.1:" + port)
        for name,bits,boldfield,psg in (("nothing",0,0,0),("up",4,1,1),("down",8,2,2),("right",2,4,8),("left",1,8,4),("fire",16,32,16)):
            link.Command("JOYSTICK","0","{0:X}".format(bits));time.sleep(0.15)
            seen = tuple(control.ReadMemory(link,0x6000,2))
            Check("Joystick : " + name,seen == (boldfield,psg),str(seen))
    finally: p.terminate();p.wait()

if __name__ == "__main__":
    os.environ.update(SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
    for part in (Memory,Times,Picture,Sound,Keyboard,Tapes,Waiting,Joystick):
        with tempfile.TemporaryDirectory() as work: part(work)
    print("{0} wrong".format(wrong))
    sys.exit(wrong != 0)
