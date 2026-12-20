#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      control.py
#       Purpose :   Control the PV-1000 emulator (on the board, or the runtime) from the PC.
#       Date :      20th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       It talks to the control part (library/control) over the board's USB-C port, or the
#       runtime's TCP port (make run ARGS=-control). The board's log is off while it does.
#       (From the C65 emulator's control.py.)
#
#       Files on the storage (SD card) can be listed, copied, renamed and deleted. A
#       cartridge can be put in, the machine reset, paused, run for some frames, its
#       joysticks held, its registers, memory and ASIC ports read, and the display saved.
#
#       Run with no arguments, or -h, for the commands. Needs pyserial for the board.
#
# *******************************************************************************************
# *******************************************************************************************

import argparse,os,socket,sys,time

DEFAULT_PORT = "COM3" if os.name == "nt" else "/dev/ttyACM0"
RUNTIME_PORT = "tcp:localhost:6565"
CHUNK = 4096                                                                    # Bytes a command carries

BUTTONS = { "up":0x01,"down":0x02,"left":0x04,"right":0x08,                    # JOY's bits
            "b1":0x10,"b2":0x20,"select":0x40,"start":0x80 }

class ControlError(Exception):
    pass

# *******************************************************************************************
#
#                               The link to the board or runtime
#
# *******************************************************************************************

class Link:
    def __init__(self,port,verbose = False):
        self.verbose = verbose
        self.buffer = b""
        if port.startswith("tcp:"):
            host,number = port[4:].rsplit(":",1)
            try:
                self.socket = socket.create_connection((host,int(number)),timeout = 5)
            except OSError as e:
                raise ControlError("Can't connect to {0} : is the runtime running with -control ? ({1})".format(port,e))
            self.socket.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
            self.serial = None
        else:
            try:
                import serial
            except ImportError:
                raise ControlError("pyserial is needed for the board : pip install pyserial")
            try:
                self.serial = serial.Serial(port,115200,timeout = 0.1)
            except serial.SerialException as e:
                raise ControlError("Can't open {0} ({1})".format(port,e))
            self.socket = None
        self._Start()

    def _Send(self,data):
        if self.socket is not None:
            self.socket.sendall(data)
        else:
            self.serial.write(data)

    def _Receive(self):
        if self.socket is not None:
            self.socket.settimeout(0.1)
            try:
                data = self.socket.recv(65536)
                if data == b"":
                    raise ControlError("The connection was closed")
                return data
            except socket.timeout:
                return b""
        return self.serial.read(max(1,self.serial.in_waiting))

    def _ReadLine(self,timeout):
        end = time.time() + timeout
        while b"\n" not in self.buffer:
            if time.time() > end:
                raise ControlError("No reply")
            self.buffer += self._Receive()
        line,self.buffer = self.buffer.split(b"\n",1)
        return line.decode("latin-1").strip()

    #
    #       Start : HELLO, until it is answered, skipping any log text before it.
    #
    def _Start(self):
        for attempt in range(5):
            self._Send(b"\nHELLO\n")
            end = time.time() + 2
            while time.time() < end:
                try:
                    line = self._ReadLine(end - time.time())
                except ControlError:
                    break
                if line.startswith("OK PV1000CONTROL"):
                    time.sleep(0.05)                                            # Anything after it : discard.
                    self.buffer = b""
                    self._Receive()
                    return
        raise ControlError("The PV-1000 does not answer : is the emulator running ?")

    #
    #       Send a command, return the reply after OK (or raise its error).
    #
    def Command(self,*words,timeout = 10):
        text = " ".join(str(w) for w in words)
        if self.verbose:
            print(">",text[:100],file = sys.stderr)
        self._Send(text.encode("latin-1") + b"\n")
        reply = self._ReadLine(timeout)
        if self.verbose:
            print("<",reply[:100],file = sys.stderr)
        if reply.startswith("ERR"):
            raise ControlError("{0} : {1}".format(words[0],reply[4:]))
        if not reply.startswith("OK"):
            raise ControlError("{0} : strange reply {1}".format(words[0],reply[:40]))
        return reply[3:]

    def Close(self):
        try:
            self.Command("BYE",timeout = 2)
        except Exception:
            pass
        if self.socket is not None:
            self.socket.close()
        else:
            self.serial.close()

def Hex(data):
    return data.hex().upper() if len(data) > 0 else ""

def Name(name):
    return Hex(name.encode("latin-1"))

# *******************************************************************************************
#
#                                   Files on the storage
#
# *******************************************************************************************

class Storage:
    def __init__(self,link):
        self.link = link

    def List(self,directory = "/"):
        reply = self.link.Command("DIR",Name(directory) or "2F")
        entries = []
        for item in reply.split(",") if reply != "" else []:
            kind,size,name = item.split(":",2)
            name = bytes.fromhex(name).decode("latin-1")
            if name not in (".",".."):
                entries.append((name,kind == "D",int(size,16)))
        return sorted(entries,key = lambda e: (not e[1],e[0].lower()))

    def Read(self,name,offset,count):
        return bytes.fromhex(self.link.Command("READ",Name(name),"{0:X}".format(offset),"{0:X}".format(count)))

    def ReadAll(self,name,progress = None):
        data = b""
        while True:
            part = self.Read(name,len(data),CHUNK)
            data += part
            if progress:
                progress(len(data))
            if len(part) < CHUNK:
                return data

    def Write(self,name,offset,data):
        self.link.Command("WRITE",Name(name),"{0:X}".format(offset),Hex(data))

    def WriteAll(self,name,data,progress = None):
        self.link.Command("CREATE",Name(name))
        for offset in range(0,len(data),CHUNK):
            self.Write(name,offset,data[offset:offset+CHUNK])
            if progress:
                progress(offset + len(data[offset:offset+CHUNK]))

    def Delete(self,name):
        self.link.Command("DELETE",Name(name))

    def Rename(self,old,new):
        self.link.Command("RENAME",Name(old),Name(new))

    def MakeDirectory(self,name):
        self.link.Command("MKDIR",Name(name))

# *******************************************************************************************
#
#                                           Commands
#
# *******************************************************************************************

def Progress(name,total):
    if total < CHUNK * 4 or not sys.stderr.isatty():
        return None
    def show(done):
        print("\r{0} : {1}%".format(name,done * 100 // max(1,total)),end = "",file = sys.stderr)
        if done >= total:
            print(file = sys.stderr)
    return show

def Number(text):
    text = text.strip().lower()
    if text.startswith("$"):
        return int(text[1:],16)
    if text.startswith("0x"):
        return int(text[2:],16)
    if text.startswith("#"):
        return int(text[1:])
    return int(text,16)

def Buttons(text):                                                              # "up+b1" -> bits ; "none" 0
    bits = 0
    for name in text.lower().split("+"):
        if name in ("","none"):
            continue
        if name not in BUTTONS:
            raise ControlError("No button {0} : {1}".format(name," ".join(BUTTONS)))
        bits |= BUTTONS[name]
    return bits

def WaitFrames(link,timeout):                                                   # Until RUN's frames are done
    end = time.time() + timeout
    while int(link.Command("STATUS").split()[1],16) != 0:
        if time.time() > end:
            raise ControlError("The frames took too long")
        time.sleep(0.02)

#
#       The bench : flat out for a time, from two STATS a time apart.
#
Z80_CLOCK = 17897727 / 5                                                        # The PV-1000's Z80, Hz
FRAME_RATE = 17897727 / 4 / (288 * 262)                                         # 59.30 frames a second

def Stats(link):
    values = link.Command("STATS").split()
    return [int(values[0],16)] + [-1 if v == "-1" else int(v,16) for v in values[1:]]

def Bench(link,seconds):
    if link.Command("GETCART") == "":
        raise ControlError("No cartridge is in : cart <file> first")
    old = int(link.Command("SPEED"),16)
    paused = link.Command("STATUS").split()[0] == "1"
    link.Command("SPEED","0")
    link.Command("RESUME")
    try:
        time.sleep(1)                                                           # (Settle.)
        a = Stats(link)
        time.sleep(seconds)
        b = Stats(link)
    finally:
        link.Command("SPEED","{0:X}".format(old))
        if paused:
            link.Command("PAUSE")
    hz,us,tstates,frames,busy = b[0],b[1] - a[1],b[2] - a[2],b[3] - a[3],b[4] - a[4]
    fps = frames * 1e6 / us
    effective = tstates * 1e6 / us
    realEffective = tstates / frames * FRAME_RATE if frames else 0
    print("Free running (flat out) for {0:.1f} seconds".format(us / 1e6))
    print("  Chip clock            : {0}".format("{0:.0f} MHz".format(hz / 1e6) if hz else "not known (the PC)"))
    print("  Frames                : {0:,} ({1:.1f} a second ; {2:.2f} times real speed)".format(frames,fps,fps / FRAME_RATE))
    print("  Z80 effective clock   : {0:.3f} MHz of T-states run ({1:.2f} times the {2:.3f} MHz it gets at real speed)".format(
        effective / 1e6,effective / realEffective if realEffective else 0,realEffective / 1e6))
    print("  Z80 clock equivalent  : {0:.3f} MHz ({1:.2f} times the real {2:.6f} MHz crystal / 5)".format(
        fps / FRAME_RATE * Z80_CLOCK / 1e6,fps / FRAME_RATE,Z80_CLOCK / 1e6))
    print("  Time in the emulation : {0:.1f}% (the rest : the menu, control, the display and USB polling)".format(busy * 100 / us))
    for core in (0,1):
        idle = b[5 + core] - a[5 + core] if b[5 + core] >= 0 and a[5 + core] >= 0 else None
        print("  Core {0} use            : {1}".format(core,"not known (the PC)" if idle is None else "{0:.1f}%".format(100 - idle * 100 / us)))

#
#       How the cores' time is divided, from TASKS and PROFILE a time apart.
#
PARTS = [("Z80","the Z80"),("video","passing the lines on (the runtime : drawing them)"),
         ("sound","counting the sound's time, and the interrupts"),
         ("frame","the joysticks, and the frame's own work"),("control","control.py's commands"),
         ("menu","the menu (F12)"),("update","COMUpdate : USB and keyboard polling"),
         ("rest","the rest of the loop (waiting, at real speed)")]

def Tasks(link):
    tasks = {}
    reply = link.Command("TASKS")
    for item in reply.split(",") if reply != "" else []:
        name,core,run = item.split(":")
        tasks[name] = (core,int(run,16))
    return tasks

def Profile(link):
    values = link.Command("PROFILE").split()
    return int(values[0],16),[int(v,16) for v in values[1:]]

def Cores(link,seconds,speed):
    if link.Command("GETCART") == "":
        raise ControlError("No cartridge is in : cart <file> first")
    old = int(link.Command("SPEED"),16)
    paused = link.Command("STATUS").split()[0] == "1"
    link.Command("SPEED","{0:X}".format(speed))
    link.Command("RESUME")
    try:
        time.sleep(1)
        s0,t0,p0 = Stats(link),Tasks(link),Profile(link)
        time.sleep(seconds)
        s1,t1,p1 = Stats(link),Tasks(link),Profile(link)
    finally:
        link.Command("SPEED","{0:X}".format(old))
        if paused:
            link.Command("PAUSE")
    us = s1[1] - s0[1]
    rate = p1[0]
    frames = s1[3] - s0[3]
    print("{0} for {1:.1f} seconds : {2:.1f} frames a second ({3:.2f} times real speed)".format(
        "Free running" if speed == 0 else "{0} times real speed".format(speed),us / 1e6,frames * 1e6 / us,
        frames * 1e6 / us / FRAME_RATE))
    if not t1:
        print("(The PC has no FreeRTOS tasks : the main loop only.)")
    run = { n:(t1[n][0],t1[n][1] - t0[n][1]) for n in t1 if n in t0 }
    if "main" in run:                                                           # It never gives way, so FreeRTOS
        others = sum(run[n][1] for n in run if run[n][0] == run["main"][0] and n != "main")
        run["main"] = (run["main"][0],us - others)                              # does not count it : the rest.
    for core in ("0","1","-"):
        names = sorted([n for n in run if run[n][0] == core],key = lambda n: -run[n][1])
        if not names:
            continue
        print()
        print("Core {0}".format(core) if core != "-" else "Not pinned (either core)")
        for n in names:
            print("  {0:<16} {1:6.1f}%".format(n,run[n][1] * 100 / us))
            if n == "main":
                total = sum(b - a for a,b in zip(p0[1],p1[1]))
                for (short,long),a,b in zip(PARTS,p0[1],p1[1]):
                    print("      {0:<10} {1:6.1f}%   {2}".format(short,(b - a) * 100 / (us * rate / 1e6),long))
    if not t1:
        for (short,long),a,b in zip(PARTS,p0[1],p1[1]):
            print("  {0:<10} {1:6.1f}%   {2}".format(short,(b - a) * 100 / (us * rate / 1e6),long))

def Main():
    parser = argparse.ArgumentParser(description = "Control the PV-1000 emulator, on the board or in the runtime.",
        formatter_class = argparse.RawDescriptionHelpFormatter,
        epilog = """commands:
  ls [dir]                      list the storage (SD card)
  get <file> [local]            copy a file from the storage
  put <local> [file]            copy a file to the storage (a name ending / : into
                                that directory, so put *.bin carts/ copies them all)
  rm <file> ...                 delete files, or empty directories
  mv <old> <new>                rename a file
  mkdir <dir>                   make a directory

  cart [file]                   put a cartridge (on the storage) in, and reset ; with
                                no file, take it out ; cart ? shows which is in
  reset                         reset the PV-1000 (the cartridge stays in)
  pause / resume                stop and start it
  run <frames>                  run that many frames (59.3 a second), then pause
  status                        paused or not, and the frame count
  joy <player> <buttons> [frames]   hold joystick 1 or 2's buttons, joined with + :
                                up down left right b1 b2 select start (none : let go).
                                With frames, for that many ; without, until changed.
  ports                         the ASIC's registers $F8-$FF, the IRQ, the line and frame
  regs [reg=value ...]          show the Z80's registers, or change them
                                (AF BC DE HL IX IY SP PC A F B C D E H L I R)
  peek <address> [count]        show memory, as the Z80 sees it
  poke <address> <byte> ...     change memory (only the RAM, $8000-$BFFF)
  shot [local]                  the display, as a PPM file (default shot.ppm)
  speed [n]                     show or set the speed : 1, 2, 4 or 8 times, 0 flat out
  bench [seconds]               run flat out (free running) for a time (default 10) :
                                the chip's clock, the Z80's effective clock and each
                                core's use. A cartridge must be in.
  cores [seconds] [speed]       how each core's time is divided : FreeRTOS's tasks, and
                                the main loop's parts (default 10 seconds, free running)

numbers are hex ($ or 0x may go before them, # for decimal).""")
    parser.add_argument("--port",help = "the board's port (default {0}), or tcp:host:port".format(DEFAULT_PORT))
    parser.add_argument("-r","--runtime",action = "store_true",help = "the runtime, at " + RUNTIME_PORT)
    parser.add_argument("-t","--timeout",type = float,default = 60,help = "seconds to wait for run's frames")
    parser.add_argument("-v","--verbose",action = "store_true",help = "show the commands sent")
    parser.add_argument("command",nargs = argparse.REMAINDER)
    args = parser.parse_args()
    if not args.command:
        parser.print_help()
        return 0
    port = args.port or (RUNTIME_PORT if args.runtime else DEFAULT_PORT)
    link = Link(port,args.verbose)
    try:
        Run(link,Storage(link),args.command,args)
    finally:
        link.Close()
    return 0

def Need(words,low,high,usage):
    if not low <= len(words) <= high:
        raise ControlError("usage : " + usage)

def Run(link,storage,words,args):
    command,words = words[0].lower(),words[1:]
    if command == "ls":
        Need(words,0,1,"ls [dir]")
        for name,isDirectory,size in storage.List(words[0] if words else "/"):
            print("{0:>10}  {1}".format("<DIR>" if isDirectory else size,name + ("/" if isDirectory else "")))
    elif command == "get":
        Need(words,1,2,"get <file> [local]")
        local = words[1] if len(words) > 1 else os.path.basename(words[0])
        data = storage.ReadAll(words[0])
        open(local,"wb").write(data)
        print("{0} : {1} bytes".format(local,len(data)))
    elif command == "put":
        Need(words,1,999,"put <local> ... [file or dir/]")
        target = words[-1] if len(words) > 1 else ""
        files = words[:-1] if len(words) > 1 else words
        if len(files) > 1 and not target.endswith("/"):
            raise ControlError("usage : put <local> ... <dir/> (several files go into a directory)")
        for local in files:
            data = open(local,"rb").read()
            name = target + os.path.basename(local) if target == "" or target.endswith("/") else target
            storage.WriteAll(name,data,Progress(name,len(data)))
            print("{0} : {1} bytes".format(name,len(data)))
    elif command == "rm":
        Need(words,1,999,"rm <file> ...")
        for name in words:
            storage.Delete(name)
    elif command == "mv":
        Need(words,2,2,"mv <old> <new>")
        storage.Rename(words[0],words[1])
    elif command == "mkdir":
        Need(words,1,1,"mkdir <dir>")
        storage.MakeDirectory(words[0])
    elif command == "cart":
        Need(words,0,1,"cart [file]")
        if words and words[0] == "?":
            reply = link.Command("GETCART")
            print(bytes.fromhex(reply).decode("latin-1") if reply != "" else "(none)")
        elif words:
            link.Command("CART",Name(words[0]))
        else:
            link.Command("CART")
    elif command == "reset":
        link.Command("RESET")
    elif command == "pause":
        link.Command("PAUSE")
    elif command == "resume":
        link.Command("RESUME")
    elif command == "run":
        Need(words,1,1,"run <frames>")
        link.Command("RUN","{0:X}".format(Number(words[0])))
        WaitFrames(link,args.timeout)
    elif command == "status":
        paused,left,frame = link.Command("STATUS").split()
        print("{0}, frame {1}{2}".format("paused" if paused == "1" else "running",int(frame,16),
                                         ", {0} to run".format(int(left,16)) if int(left,16) else ""))
    elif command == "joy":
        Need(words,2,3,"joy <player> <buttons> [frames]")
        player = int(words[0])
        if player not in (1,2):
            raise ControlError("The player is 1 or 2")
        frames = int(words[2]) if len(words) > 2 else 0
        link.Command("JOY",player - 1,"{0:X}".format(Buttons(words[1])),"{0:X}".format(frames))
    elif command == "ports":
        regs,irq,line,frame = link.Command("PORTS").split()
        regs = bytes.fromhex(regs)
        print("  ".join("${0:02X}={1:02X}".format(0xF8 + i,b) for i,b in enumerate(regs)))
        print("IRQ {0}  line {1}  frame {2}".format(irq,int(line,16),int(frame,16)))
    elif command == "regs":
        names = ["AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF"]
        for setting in words:
            if "=" not in setting:
                raise ControlError("usage : regs [reg=value ...]")
            reg,value = setting.split("=",1)
            link.Command("SETREG",reg.upper(),"{0:X}".format(Number(value)))
        values = link.Command("REGS").split()
        print("  ".join("{0}={1}".format(n,v) for n,v in zip(names[:8],values[:8])))
        print("  ".join("{0}={1}".format(n,v) for n,v in zip(names[8:],values[8:])))
    elif command == "peek":
        Need(words,1,2,"peek <address> [count]")
        address = Number(words[0])
        count = Number(words[1]) if len(words) > 1 else 0x40
        data = b""
        while len(data) < count:
            n = min(CHUNK,count - len(data))
            data += bytes.fromhex(link.Command("PEEK","{0:X}".format(address + len(data)),"{0:X}".format(n)))
        for i in range(0,len(data),16):
            row = data[i:i+16]
            text = "".join(chr(b) if 0x20 <= b < 0x7F else "." for b in row)
            print("{0:04X}  {1:<48} {2}".format((address + i) & 0xFFFF," ".join("{0:02X}".format(b) for b in row),text))
    elif command == "poke":
        Need(words,2,999,"poke <address> <byte> ...")
        data = bytes(Number(w) & 0xFF for w in words[1:])
        link.Command("POKE","{0:X}".format(Number(words[0])),Hex(data))
    elif command == "speed":
        Need(words,0,1,"speed [n]")
        reply = link.Command("SPEED",*(["{0:X}".format(int(words[0]))] if words else []))
        n = int(reply,16)
        print("flat out" if n == 0 else "{0} times".format(n))
    elif command == "bench":
        Need(words,0,1,"bench [seconds]")
        Bench(link,float(words[0]) if words else 10.0)
    elif command == "cores":
        Need(words,0,2,"cores [seconds] [speed]")
        Cores(link,float(words[0]) if words else 10.0,int(words[1]) if len(words) > 1 else 0)
    elif command == "shot":
        Need(words,0,1,"shot [local]")
        local = words[0] if words else "shot.ppm"
        link.Command("SHOT",Name("shot.ppm"))
        data = storage.ReadAll("shot.ppm")
        storage.Delete("shot.ppm")
        open(local,"wb").write(data)
        print("{0} : {1} bytes".format(local,len(data)))
    else:
        raise ControlError("Unknown command {0} (-h for the commands)".format(command))

if __name__ == "__main__":
    try:
        sys.exit(Main())
    except ControlError as e:
        print("Error :",e,file = sys.stderr)
        sys.exit(1)
    except (FileNotFoundError,PermissionError) as e:
        print("Error :",e,file = sys.stderr)
        sys.exit(1)
