#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      enhtest.py
#       Purpose :   Check every bit of the enhancements' control register, headless, with the
#                   test cartridge (enhtest.asm) and control.py.
#       Date :      20th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       Needs build/pv1000 (make emulator) and disks/demo/enhtest.bin (make, here).
#
#       1.  The emulator is started headless, with the control link (-control).
#       2.  The cartridge's own results (bits 0, 1 and 2) are read from $BF00 and checked.
#       3.  The display is saved (control.py shot) and checked for bits 3, 4 and 5 :
#           columns 0 and 31 shown, the Tile Mask's colours, the sprites' sizes and flips
#           (each flip compared with the unflipped sprite, pixel by pixel), and which sprite
#           is on top.
#       4.  It is paused and reset : the cartridge must be as loaded again, and the
#           enhancements off.
#       5.  It is run again, headless, recording its sound (-wav), for bit 6 : part 3 of
#           the cartridge plays a sequence of sounds a second each (enhtest.asm says what),
#           and each is measured : its level (RMS), how often it crosses 0 (a square of
#           291Hz twice each cycle ; noise much more often), and how it dies away.
#
#       Prints each check, and exits with 1 if any failed.
#

import math,os,struct,subprocess,sys,tempfile,time,wave

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__),"..",".."))
EMULATOR = os.path.join(ROOT,"build","pv1000")
CONTROL = os.path.join(ROOT,"source","scripts","control.py")
CARTRIDGE = os.path.join(ROOT,"disks","demo","enhtest.bin")

#
#       Where a PV-1000 pixel is on the 1280 x 720 display, with 32 columns shown : each is
#       4 across and 3 down, column 0 starts at 128, and line 0 is 24 lines (of border) down.
#
def DisplayXY(x,line):
    return 128 + x * 4 + 1,(24 + line) * 3 + 1                                  # (+1 : inside the block)

COLOURS = { (0,0,0):0,(255,0,0):1,(0,255,0):2,(255,255,0):3,                    # RGB -> PV-1000 colour
            (0,0,255):4,(255,0,255):5,(0,255,255):6,(255,255,255):7 }

failures = 0

def Check(name,ok,detail = ""):
    global failures
    print("  {0:4}  {1}{2}".format("ok" if ok else "FAIL",name," : " + detail if detail else ""))
    if not ok:
        failures += 1

#
#       A control.py command, its output as text.
#
def Control(*arguments):
    result = subprocess.run([sys.executable,CONTROL,"-r"] + list(arguments),capture_output = True,text = True,timeout = 30)
    if result.returncode != 0:
        raise RuntimeError("control.py {0} : {1}".format(" ".join(arguments),result.stderr.strip()))
    return result.stdout

#
#       Bytes from memory, with control.py's peek (lines of "ADDR  bytes  text").
#
def Peek(address,count):
    data = []
    for line in Control("peek","{0:X}".format(address),"{0:X}".format(count)).splitlines():
        data += [int(b,16) for b in line[6:6 + 16 * 3].split()]
    return data[:count]

#
#       A PPM file (P6, 255) : width, height and the pixels.
#
def ReadPPM(name):
    data = open(name,"rb").read()
    fields,position = [],0
    while len(fields) < 4:                                                      # P6 width height 255
        while data[position:position + 1].isspace():
            position += 1
        start = position
        while not data[position:position + 1].isspace():
            position += 1
        fields.append(data[start:position])
    position += 1
    width,height = int(fields[1]),int(fields[2])
    return width,height,data[position:]

def Colour(screen,x,line):
    width,height,pixels = screen
    dx,dy = DisplayXY(x,line)
    p = (dy * width + dx) * 3
    return COLOURS.get(tuple(pixels[p:p + 3]),-1)

#
#       A block of PV-1000 pixels, as a list of rows of colours.
#
def Block(screen,x,line,width,height):
    return [[Colour(screen,x + i,line + j) for i in range(width)] for j in range(height)]

#
#       Bit 6, the sound : the cartridge's part 3 recorded, and each of its steps measured.
#
FPS = 59.30                                                                     # Frames a second
STEP = 60                                                                       # Frames a step of part 3

def SoundChecks():
    print("Bit 6 : the sound")
    name = os.path.join(tempfile.mkdtemp(),"enhtest.wav")
    subprocess.run([EMULATOR,"-headless","-speed","max","-cart",CARTRIDGE,"-frames","700","-wav",name],
                   stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,timeout = 60)
    w = wave.open(name)
    rate,n = w.getframerate(),w.getnframes()
    samples = struct.unpack("<{0}h".format(n),w.readframes(n))
    start = next(i for i,v in enumerate(samples) if abs(v) > 1000)              # Silent until step 0
    stepSamples = int(rate * STEP / FPS)
    #
    #       A part of a step : from and to (seconds into it).
    #
    def Part(step,t0,t1):
        a = start + step * stepSamples
        return samples[a + int(t0 * rate):a + int(t1 * rate)]
    def RMS(part):
        return math.sqrt(sum(v * v for v in part) / len(part))
    def Crossings(part):                                                        # Crossings of 0 a second
        return sum(1 for i in range(1,len(part)) if (part[i - 1] < 0) != (part[i] < 0)) * rate / len(part)
    level = [RMS(Part(k,0.2,0.8)) for k in range(7)]                            # (The middle of each.)
    full = level[0]
    Check("standard : a square ({0:.0f} crossings a second, 582 expected)".format(Crossings(Part(0,0.2,0.8))),
          abs(Crossings(Part(0,0.2,0.8)) - 582) < 20)
    Check("bit 6 on, volume 15 : as loud as standard",abs(level[1] / full - 1) < 0.05,"{0:.3f}".format(level[1] / full))
    Check("volume 9 : 1/8 as loud (-18dB)",abs(level[2] / full - 0.125) < 0.02,"{0:.3f}".format(level[2] / full))
    noise = Crossings(Part(3,0.2,0.8))
    Check("noise period 62 : noise ({0:.0f} crossings a second)".format(noise),noise > 2000)
    early,late,end = RMS(Part(4,0.0,0.1)),RMS(Part(4,0.3,0.4)),RMS(Part(4,0.6,0.9))
    Check("the envelope dies away over 0.5 seconds",early > 3 * late and late > 3 * end and end < full * 0.02,
          "{0:.0f} {1:.0f} {2:.0f}".format(early,late,end))
    Check("bit 6 off again : standard (the volume and envelope not used)",abs(level[5] / full - 1) < 0.05,
          "{0:.3f}".format(level[5] / full))
    Check("the sound off : silent",level[6] < full * 0.01,"{0:.0f}".format(level[6]))

def main():
    if not os.path.exists(CARTRIDGE) or not os.path.exists(EMULATOR):
        sys.exit("Needs build/pv1000 and disks/demo/enhtest.bin : make emulator, then make in source/demo")
    emulator = subprocess.Popen([EMULATOR,"-headless","-control","-cart",CARTRIDGE],
                                stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
    try:
        #
        #       Wait for the link, then for part 1 to finish ($BF1F = $AA).
        #
        for _ in range(50):
            try:
                Control("status")
                break
            except Exception:
                time.sleep(0.2)
        for _ in range(50):
            results = Peek(0xBF00,0x20)
            if results[0x1F] == 0xAA:
                break
            time.sleep(0.2)
        print("Bit 0 : 32K of RAM")
        Check("off : $8000 is seen at $B800",results[0] == 0x11,"${0:02X}".format(results[0]))
        Check("off : $C000 is nothing",results[1] == 0xFF,"${0:02X}".format(results[1]))
        Check("on : $8000 is separate from $B800",results[2] == 0x11 and results[3] == 0x22,
              "$B800 ${0:02X}, $8000 ${1:02X}".format(results[2],results[3]))
        Check("on : $C000 and $FFFF are RAM",results[4] == 0x33 and results[5] == 0x44,
              "${0:02X} ${1:02X}".format(results[4],results[5]))
        Check("off again : mirrored again",results[6] == 0x11 and results[7] == 0xFF,
              "$8000 ${0:02X}, $C000 ${1:02X}".format(results[6],results[7]))
        print("Bit 1 : $0000-$7FFF can be written")
        rom = results[8]
        Check("off : the cartridge can't be written",results[9] == rom,"${0:02X}".format(results[9]))
        Check("on : it can",results[0x0A] == 0x5A,"${0:02X}".format(results[0x0A]))
        Check("on : the cartridge's copies are separate",results[0x0B] == rom,"${0:02X}".format(results[0x0B]))
        Check("off again : read only, keeping what was written",results[0x0C] == 0x5A,"${0:02X}".format(results[0x0C]))
        print("Bit 2 : the faster CPU")
        normal = results[0x0D] | (results[0x0E] << 8)
        fast = results[0x0F] | (results[0x10] << 8)
        Check("normal speed : about 890 loops a frame",850 <= normal <= 930,str(normal))
        Check("faster : about 20,200 (30MHz, never stopped)",19500 <= fast <= 21000,"{0} ({1:.1f} times)".format(fast,fast / max(normal,1)))
        #
        #       The screen.
        #
        time.sleep(0.5)                                                         # (Part 2 is quick.)
        shot = os.path.join(tempfile.mkdtemp(),"enhtest.ppm")
        Control("shot",shot)
        screen = ReadPPM(shot)
        print("Bit 3 : all 32 columns")
        left = Block(screen,0,0,16,192)
        right = Block(screen,240,0,16,192)
        Check("columns 0 and 1 are shown ('<')",any(any(c == 7 for c in row) for row in left))
        Check("columns 30 and 31 are shown ('>')",any(any(c == 7 for c in row) for row in right))
        print("Bit 5 : the Tile Mask")
        for colour in range(1,8):
            line = (1 + colour) * 8                                             # Rows 2-8
            block = Block(screen,32,line,72,8)                                  # 'TILE MASK' : columns 4-12
            seen = set(c for row in block for c in row) - { 0 }
            Check("row {0} is colour {1} only".format(1 + colour,colour),seen == { colour },str(sorted(seen)))
        print("Bit 4 : sprites")
        f1 = Block(screen,16,96,8,8)                                            # 1x 'F' at X 20 -> 16
        f2 = Block(screen,32,96,16,16)                                          # 2x, X 40 : its left 32
        f4 = Block(screen,56,96,32,32)                                          # 4x, X 72 : its left 56
        Check("2x is 1x, each pixel doubled",f2 == [[f1[j // 2][i // 2] for i in range(16)] for j in range(16)])
        Check("4x is 1x, each pixel 4 times",f4 == [[f1[j // 4][i // 4] for i in range(32)] for j in range(32)])
        flipV = Block(screen,146,96,16,16)
        flipH = Block(screen,176,96,16,16)
        flipVH = Block(screen,206,96,16,16)
        Check("vertical flip",flipV == f2[::-1])
        Check("horizontal flip",flipH == [row[::-1] for row in f2])
        Check("both flips",flipVH == [row[::-1] for row in f2[::-1]])
        #       The 8x 'F' : X 48, Y 168 (the centre), so its left is 16, its top line 136.
        #       It is 64 lines tall, so it is cut off
        #       after line 191. Its stem is the font's column 1 (the font is a pixel in from
        #       the left), so 8 pixels on : X 24-31.
        Check("8x is drawn to line 191, and not above its top",Colour(screen,24,191) == 7 and Colour(screen,24,135) == 0)
        Check("sprite 0 is on top of sprite 1",Colour(screen,102,106) == 4,"colour {0}".format(Colour(screen,102,106)))
        #
        #       A reset.
        #
        print("A reset")
        Control("pause")
        Control("reset")
        Check("the cartridge is as loaded",Peek(0x3F00,1)[0] == rom)
        Check("the enhancements are off ($C000 is nothing)",Peek(0xC000,1)[0] == 0xFF)
    finally:
        emulator.terminate()
        emulator.wait()
    SoundChecks()
    print("All passed" if failures == 0 else "{0} failed".format(failures))
    sys.exit(1 if failures else 0)

main()
