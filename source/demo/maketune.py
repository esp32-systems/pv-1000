# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      maketune.py
#       Purpose :   Make the sound demo's tune (tune.inc), for demosound.asm
#       Date :      20th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       The tune is Beethoven's "Ode to Joy" (public domain), in G : the melody, a bass and
#       drums. It is a list of steps, each 3 bytes, played one every 8 frames (a quarter
#       note is 2 steps, about 111 beats a minute) :
#
#           byte 0      the melody (channel 3, $FA)
#           byte 1      the bass (channel 2, $F9)
#           byte 2      the drum (channel 1) : 0 none, 1 hi-hat, 2 snare
#
#       For the melody and the bass : HOLD ($FF) keeps the note that is playing ; REST (63)
#       stops the square ; anything else is a new note's P (bits 0-5 of $F8-$FA).
#
#       A square plays 8739Hz / (63 - P) (documents/development/hardware.md), so a note of f Hz is
#       P = 63 - 8739 / f, rounded. That is coarse at the top (a step of P is a big step in
#       pitch), and the lowest note is 8739 / 62 = 141Hz, so the tune is kept between D3 and
#       D5. (It is a little out of tune, as the PV-1000's own games are.)
#
#       Usage : python3 maketune.py tune.inc
#

import sys

HOLD = 0xFF                                                                     # The note playing goes on
REST = 63                                                                       # The square stopped
STEPS_PER_BAR = 8                                                               # 4 quarter notes of 2 steps

NAMES = { "C":0,"C#":1,"D":2,"D#":3,"E":4,"F":5,"F#":6,"G":7,"G#":8,"A":9,"A#":10,"B":11 }

#
#       P for a note, e.g. "G4" : its frequency (A4 = 440Hz, equal temperament), then
#       63 - 8739 / f, rounded, which must be 1-62 (P = 0 is the lowest the chip can play,
#       141Hz, but it is not used).
#
def period(note):
    name,octave = note[:-1],int(note[-1])
    midi = 12 * (octave + 1) + NAMES[name]                                      # C4 is 60, A4 69
    f = 440.0 * 2 ** ((midi - 69) / 12.0)
    p = round(63 - 8739.0 / f)
    assert 1 <= p <= 62,"{0} can't be played".format(note)
    return p

#
#       The melody : (note, steps). A quarter is 2 steps, a dotted quarter 3, an eighth 1,
#       a half 4. Phrase A ends on A4, phrase B on G4 ; the bridge goes away and back.
#
OPENING = [("B4",2),("B4",2),("C5",2),("D5",2),("D5",2),("C5",2),("B4",2),("A4",2),
           ("G4",2),("G4",2),("A4",2),("B4",2)]
PHRASE_A = OPENING + [("B4",3),("A4",1),("A4",4)]
PHRASE_B = OPENING + [("A4",3),("G4",1),("G4",4)]
BRIDGE = [("A4",2),("A4",2),("B4",2),("G4",2),
          ("A4",2),("B4",1),("C5",1),("B4",2),("G4",2),
          ("A4",2),("B4",1),("C5",1),("B4",2),("A4",2),
          ("G4",2),("A4",2),("D4",4)]
MELODY = PHRASE_A + PHRASE_B + BRIDGE + PHRASE_B

#
#       The bass : a note each bar, played on its first and fifth steps (beats 1 and 3) ;
#       one for each of the tune's 16 bars.
#
BASS = ["G3","D3","G3","D3",                                                    # Phrase A
        "G3","D3","G3","G3",                                                    # Phrase B
        "D3","G3","D3","D3",                                                    # The bridge
        "G3","D3","G3","G3"]                                                    # Phrase B

#
#       The drums, each bar : a hi-hat on beats 1 and 3, a snare on 2 and 4.
#
DRUMS = [1,0,2,0,1,0,2,0]

def main():
    melody = []                                                                 # A byte a step
    for note,steps in MELODY:
        melody += [period(note)] + [HOLD] * (steps - 1)                         # The note, then held
    bars = len(melody) // STEPS_PER_BAR
    assert len(melody) % STEPS_PER_BAR == 0 and bars == len(BASS),"the bars don't add up"
    bass = []
    for b in range(bars):                                                       # Beats 1 and 3
        p = period(BASS[b])
        bass += [p,HOLD,HOLD,HOLD,p,HOLD,HOLD,HOLD]
    drums = DRUMS * bars
    out = ["; *** Made by maketune.py : do not edit ***",
           "; The tune : {0} steps of 3 bytes : melody, bass, drum.".format(len(melody)),
           "",
           "Tune:"]
    for b in range(bars):                                                       # A line a bar
        steps = range(b * STEPS_PER_BAR,(b + 1) * STEPS_PER_BAR)
        out.append("\tdb\t" + ",".join("{0},{1},{2}".format(melody[s],bass[s],drums[s]) for s in steps) +
                   "\t\t; bar {0}".format(b + 1))
    out += ["TuneEnd:",""]
    open(sys.argv[1],"w").write("\n".join(out))

main()
