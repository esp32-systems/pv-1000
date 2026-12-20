#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      cartridge_test.py
#       Purpose :   The cartridge test (plan phase 9) : every cartridge run headless, with
#                   random presses, and its memory and port accesses checked.
#       Date :      20th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       Needs build/pv1000test (make accesstest in source/apps/pv1000). Each cartridge in
#       roms/ and roms/inufoto/ is run flat out for the time given (default 300 seconds),
#       several at once, with both joysticks pressed at random. The record each makes is
#       checked :
#
#           (i)   it only uses ports $F8-$FF
#           (ii)  it does not use the ROM's mirrors : an 8K cartridge only $0000-$1FFF,
#                 a 16K one $0000-$7FFF (the rule as given). Every access past the ROM's
#                 own size is listed as well.
#           (iii) it does not use the RAM's mirrors : all RAM reads and writes in $B800-$BFFF
#
#       The results go to documents/mirror.md.
#
# *******************************************************************************************
# *******************************************************************************************

import argparse,concurrent.futures,os,re,subprocess,sys,time,zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__),"..",".."))
EMULATOR = os.path.join(ROOT,"build","pv1000test")
ACC_FETCH,ACC_READ,ACC_WRITE,ACC_VIDEO = 1,2,4,8
ACC_IN,ACC_OUT = 1,2
RAM_LOW,RAM_HIGH = 0xB800,0xBFFF                                                # Rule (iii) : where the 2K is used

def Cartridges():
    found = []
    for folder,pattern in (("roms",r"\.bin$"),(os.path.join("roms","inufoto"),r"\.rom$")):
        path = os.path.join(ROOT,folder)
        for name in sorted(os.listdir(path),key = str.lower):
            if re.search(pattern,name,re.I):
                found.append(os.path.join(path,name))
    return found

def RunOne(cartridge,seconds,work):
    name = os.path.splitext(os.path.basename(cartridge))[0]
    record = os.path.join(work,name + ".acc")
    seed = zlib.crc32(name.encode()) | 1
    result = subprocess.run([EMULATOR,"-headless","-speed","0","-cart",cartridge,"-seconds",str(seconds),
                             "-random",str(seed),"-access",record],capture_output = True,text = True,
                            timeout = seconds + 120)
    frames = re.search(r"^(\d+) frames",result.stdout,re.M)
    return cartridge,record,int(frames.group(1)) if frames else 0,seed

# *******************************************************************************************
#
#                                       The checks
#
# *******************************************************************************************

def Ranges(addresses,width = 4):                                                # [1,2,3,7] -> "$0001-$0003, $0007"
    addresses = sorted(addresses)
    parts = []
    i = 0
    while i < len(addresses):
        j = i
        while j + 1 < len(addresses) and addresses[j+1] == addresses[j] + 1:
            j += 1
        f = "${{{0}:0" + str(width) + "X}}"
        parts.append(f.format(0).format(addresses[i]) if i == j else
                     (f.format(0) + "-" + f.format(1)).format(addresses[i],addresses[j]))
        i = j + 1
    return ", ".join(parts) if parts else "none"

def PCs(addresses,pcs):                                                         # A few of the PCs they came from
    found = sorted(set(pcs[a] for a in addresses))
    text = ", ".join("${0:04X}".format(p) for p in found[:8])
    return text + (" ..." if len(found) > 8 else "")

def Check(cartridge,record):
    data = open(record,"rb").read()
    access,ports = data[:0x10000],data[0x10000:0x10100]
    pcData = data[0x10100:]
    pcs = [pcData[i*2] | (pcData[i*2+1] << 8) for i in range(0x10000)]
    portPCs = [pcData[0x20000+i*2] | (pcData[0x20000+i*2+1] << 8) for i in range(0x100)]
    size = os.path.getsize(cartridge)
    window = 0x2000 if size <= 0x2000 else 0x8000                               # Rule (ii), as given
    cpu = lambda a,bits: access[a] & bits
    r = { "size":size,"window":window }
    #
    #       (i) ports
    #
    used = [p for p in range(0x100) if ports[p]]
    bad = [p for p in used if p < 0xF8]
    r["portsUsed"] = used
    r["badPorts"] = [(p,ports[p],portPCs[p]) for p in bad]
    #
    #       (ii) ROM
    #
    rom = [a for a in range(0x8000) if cpu(a,ACC_FETCH | ACC_READ)]
    r["romUsed"] = rom
    r["romOutside"] = [a for a in rom if a >= window]
    r["romPastSize"] = [a for a in rom if a >= size]
    r["romWrites"] = [a for a in range(0x8000) if cpu(a,ACC_WRITE)]
    r["videoRomPastSize"] = [a for a in range(0x8000) if access[a] & ACC_VIDEO and a >= size]
    #
    #       (iii) RAM, and the unused space above it
    #
    ram = [a for a in range(0x8000,0xC000) if cpu(a,ACC_READ | ACC_WRITE | ACC_FETCH)]
    r["ramUsed"] = ram
    r["ramOutside"] = [a for a in ram if not RAM_LOW <= a <= RAM_HIGH]
    r["videoRam"] = [a for a in range(0x8000,0xC000) if access[a] & ACC_VIDEO]
    r["high"] = [a for a in range(0xC000,0x10000) if cpu(a,ACC_READ | ACC_WRITE | ACC_FETCH)]
    r["pcs"] = pcs
    r["pass"] = [not bad,not r["romOutside"],not r["ramOutside"]]
    return r

# *******************************************************************************************
#
#                                       The report
#
# *******************************************************************************************

def Report(results,seconds,output):
    yes = lambda ok: "yes" if ok else "**NO**"
    lines = ["# Cartridge test : ports and mirroring","",
        "The results of plan phase 9, written by `source/scripts/cartridge_test.py`. Run the script again rather than editing them; only the *Notes* section at the end is written by hand, and it is kept.","",
        "## Method","",
        "- **Emulator:** `build/pv1000test` (`make accesstest`) notes every Z80 memory read, opcode fetch, write, `IN` and `OUT`, and every memory read the video makes.",
        "- **Run:** each cartridge ran headless and flat out for {0} seconds of real time.".format(seconds),
        "- **Presses:** both joysticks were pressed at random, each combination held for 1 to 32 frames. Every button was down a quarter of the time, and Start and Select an eighth. The seed comes from the name, so a run can be repeated.",
        "- **The checks:**",
        "  - (i) only ports $F8–$FF are used (the port's low byte);",
        "  - (ii) the ROM's mirrors are not used: an 8K cartridge only $0000–$1FFF, a 16K one $0000–$7FFF (the rule as given). Any read past the ROM's own size is also listed;",
        "  - (iii) the RAM's mirrors are not used: all RAM reads and writes are in $B800–$BFFF.",
        "","## Results","",
        "| Cartridge | Size | Frames | (i) ports | (ii) ROM | (iii) RAM | Ports used | ROM used | RAM used |",
        "|---|---|---|---|---|---|---|---|---|"]
    for cartridge,frames,seed,r in results:
        name = os.path.relpath(cartridge,os.path.join(ROOT,"roms"))
        lines.append("| {0} | {1}K | {2:,} | {3} | {4} | {5} | {6} | {7} | {8} |".format(
            name,r["size"] // 1024 if r["size"] % 1024 == 0 else "{0:.1f}".format(r["size"] / 1024),frames,
            yes(r["pass"][0]),yes(r["pass"][1]),yes(r["pass"][2]),
            Ranges(r["portsUsed"],2),Ranges(r["romUsed"]) if len(r["romUsed"]) < 2 else
                "${0:04X}-${1:04X}".format(min(r["romUsed"]),max(r["romUsed"])),
            "${0:04X}-${1:04X}".format(min(r["ramUsed"]),max(r["ramUsed"])) if r["ramUsed"] else "none"))
    lines += ["","*ROM used* and *RAM used* give the lowest and highest addresses the Z80 touched.","",
        "The video reads its tile map from RAM too, at $FE's address (every cartridge sets $FE to $B8, so $B800–$BBFF); those reads are not counted in (iii).",""]
    lines += ["## Details",""]
    for cartridge,frames,seed,r in results:
        name = os.path.relpath(cartridge,os.path.join(ROOT,"roms"))
        notes = []
        if r["badPorts"]:
            notes.append("- Ports outside $F8–$FF: " + "; ".join("${0:02X} ({1}, last at PC ${2:04X})".format(
                p,"/".join(w for w,b in (("IN",ACC_IN),("OUT",ACC_OUT)) if f & b),pc) for p,f,pc in r["badPorts"]))
        if r["romOutside"]:
            notes.append("- ROM read outside ${0:04X}–${1:04X}: {2} (from PC {3})".format(0,r["window"] - 1,
                Ranges(r["romOutside"]),PCs(r["romOutside"],r["pcs"])))
        if r["romPastSize"] and r["romPastSize"] != r["romOutside"]:
            notes.append("- Read past the ROM's {0} bytes: {1} (from PC {2})".format(r["size"],
                Ranges(r["romPastSize"]),PCs(r["romPastSize"],r["pcs"])))
        if r["romWrites"]:
            notes.append("- Writes to the ROM: {0} (from PC {1})".format(Ranges(r["romWrites"]),PCs(r["romWrites"],r["pcs"])))
        if r["videoRomPastSize"]:
            notes.append("- The video read past the ROM's size: " + Ranges(r["videoRomPastSize"]))
        if r["ramOutside"]:
            notes.append("- RAM used outside $B800–$BFFF: {0} (from PC {1})".format(Ranges(r["ramOutside"]),
                PCs(r["ramOutside"],r["pcs"])))
        if r["high"]:
            notes.append("- $C000–$FFFF (nothing there) used: {0} (from PC {1})".format(Ranges(r["high"]),PCs(r["high"],r["pcs"])))
        if notes:
            lines += ["### " + name,""] + notes + [""]
    notes = ""                                                                  # A "## Notes" section, written by
    if os.path.exists(output):                                                  # hand, is kept.
        old = open(output).read()
        if "\n## Notes" in old:
            notes = old[old.index("\n## Notes"):]
    open(output,"w").write("\n".join(lines).rstrip("\n") + "\n" + notes)

def Main():
    parser = argparse.ArgumentParser(description = "The cartridge test (plan phase 9).")
    parser.add_argument("-s","--seconds",type = int,default = 300,help = "seconds each cartridge runs (default 300)")
    parser.add_argument("-j","--jobs",type = int,default = max(1,(os.cpu_count() or 2) - 2),help = "how many run at once")
    parser.add_argument("-w","--work",default = os.path.join(ROOT,"build","cartridge_test"),help = "where the records go")
    parser.add_argument("-r","--report",action = "store_true",help = "only write the report, from the records of the last run")
    parser.add_argument("-o","--output",default = os.path.join(ROOT,"documents","mirror.md"),help = "the report")
    args = parser.parse_args()
    if args.report:                                                             # From the last run's records
        frames = {}
        if os.path.exists(os.path.join(args.work,"frames.txt")):
            for line in open(os.path.join(args.work,"frames.txt")):
                name,count,seconds = line.rstrip("\n").rsplit("\t",2)
                frames[name] = (int(count),int(seconds))
        results = []
        for c in Cartridges():
            record = os.path.join(args.work,os.path.splitext(os.path.basename(c))[0] + ".acc")
            count,seconds = frames.get(os.path.basename(c),(0,args.seconds))
            results.append((c,count,0,Check(c,record)))
        Report(results,seconds,args.output)
        print("Written",args.output)
        return
    if not os.path.exists(EMULATOR):
        sys.exit("No {0} : make accesstest in source/apps/pv1000".format(EMULATOR))
    os.makedirs(args.work,exist_ok = True)
    if os.path.exists(os.path.join(args.work,"frames.txt")):
        os.remove(os.path.join(args.work,"frames.txt"))
    cartridges = Cartridges()
    print("{0} cartridges, {1} at once, {2}s each".format(len(cartridges),args.jobs,args.seconds),flush = True)
    done = {}
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for cartridge,record,frames,seed in pool.map(lambda c: RunOne(c,args.seconds,args.work),cartridges):
            done[cartridge] = (frames,seed,Check(cartridge,record))
            with open(os.path.join(args.work,"frames.txt"),"a") as f:              # (For --report.)
                f.write("{0}\t{1}\t{2}\n".format(os.path.basename(cartridge),frames,args.seconds))
            print("{0} : {1:,} frames".format(os.path.basename(cartridge),frames),flush = True)
    Report([(c,) + done[c] for c in cartridges],args.seconds,args.output)
    print("Written",args.output)

if __name__ == "__main__":
    Main()
