#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      makepatterns.py
#       Purpose :   The data for the Tile Mask demo cartridge (demo.asm) : the tile patterns
#                   (a font, and the balls), and the balls' starting places and speeds.
#       Date :      20th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       Writes patterns.inc, which demo.asm includes. Run by the Makefile.
#
#       A PV-1000 tile is 32 bytes : 8 bytes the hardware doesn't use (the enhancements use
#       them as a sprite's mask : a 1 bit is drawn), then 8 bytes each of red, green and
#       blue, a byte a row, bit 7 on the left.
#
#       Tiles $00-$3F : the characters $20-$5F, from the debugger's 5 x 7 font (5 bytes a
#                       character, a byte a column, bit 0 the top row). They are white (the
#                       same bits in red, green and blue), so the Tile Mask can colour them. Their mask is
#                       their shape too, so they can also be used as sprites.
#       Tiles $40-$43 : balls, for the sprites : a round mask, and bands of colour.
#
#       Usage : makepatterns.py <debugger_font.c> <patterns.inc>
#

import random,re,sys

FIRST_CHARACTER = 0x20                                                          # Tile 0 is a space
CHARACTERS = 64                                                                 # $20-$5F : capitals, figures
BALLS = 4                                                                       # Tiles $40-$43
SPRITES = 32
LEFT,RIGHT = 16,240                                                             # The pixels shown : columns 2-29
TOP,BOTTOM = 0,192                                                              # and the 192 lines

#
#       Read the font : every 0x.. number in the C file's array. The comments are taken out
#       first, as they name each character by its code ("// 0x20 (space)").
#
def ReadFont(name):
    text = open(name).read()
    text = re.sub(r"//.*","",text)                                              # No comments
    text = text[text.index("{"):]                                               # From the array's start
    return [int(n,16) for n in re.findall(r"0x([0-9A-Fa-f]{2})",text)]

#
#       A character's 8 rows : the 5 columns go in bits 6-2 (a pixel in from the left),
#       the 7 rows in rows 0-6 (row 7 is the gap below).
#
def CharacterRows(font,character):
    columns = font[(character - FIRST_CHARACTER) * 5:][:5]
    rows = []
    for row in range(8):
        byte = 0
        for x in range(5):
            if columns[x] & (1 << row):
                byte |= 0x40 >> x
        rows.append(byte)
    return rows

#
#       A ball : round, with a band of colour on each row, the bands moved on by two for
#       each ball so that they differ. A white highlight near the top left.
#
BALL_MASK = [ 0x3C,0x7E,0xFF,0xFF,0xFF,0xFF,0x7E,0x3C ]
BANDS = [ 4,6,2,3,1,5,4,6 ]                                                     # Colours : R + 2G + 4B

def BallTile(n):
    red,green,blue = [],[],[]
    for row in range(8):
        colour = BANDS[(row + 2 * n) % len(BANDS)]
        bits = BALL_MASK[row]
        if row == 2:                                                            # The highlight : white
            highlight = 0x20
        else:
            highlight = 0
        red.append((bits if colour & 1 else 0) | highlight)
        green.append((bits if colour & 2 else 0) | highlight)
        blue.append((bits if colour & 4 else 0) | highlight)
    return BALL_MASK + red + green + blue

#
#       32 bytes as two lines of db.
#
def Lines(comment,tile):
    out = ["; " + comment]
    for half in (tile[:16],tile[16:]):
        out.append("\tdb\t" + ",".join("${0:02X}".format(b) for b in half))
    return out

def main():
    if len(sys.argv) != 3:
        sys.exit("Usage : makepatterns.py <debugger_font.c> <patterns.inc>")
    font = ReadFont(sys.argv[1])
    out = ["; Made by makepatterns.py : do not edit.",""]
    out.append("Patterns:\t\t\t\t\t\t\t; Tile 0 : at the pattern bank's start")
    for c in range(CHARACTERS):                                                 # The font : white
        rows = CharacterRows(font,FIRST_CHARACTER + c)
        name = chr(FIRST_CHARACTER + c)
        out += Lines("Tile ${0:02X} : '{1}'".format(c,name),rows + rows + rows + rows)     # Mask, R, G, B : all the shape
    for b in range(BALLS):
        out += Lines("Tile ${0:02X} : ball {1}".format(CHARACTERS + b,b),BallTile(b))
    #
    #       The sprites : X, Y (the centre), tile, control (bits 0-1 the size, no flips).
    #       The big ones are the highest numbered, so the small ones pass in front of them.
    #       Then each ball's speeds, X and Y (from -3 to 3, never 0), and how far it can go :
    #       X from the least to the most + 1, then Y. A ball is 8 x size across, and X and Y
    #       are its centre, so it must stay 4 x size from each edge : a bigger ball must turn
    #       sooner. The same every time (a fixed seed).
    #
    random.seed(1000)
    sizes = []                                                                  # Size bits, each sprite :
    for s in range(SPRITES):                                                    # 18 at 1x, 8 at 2x,
        sizes.append(0 if s < 18 else 1 if s < 26 else 2 if s < 30 else 3)      # 4 at 4x, 2 at 8x.
    out += ["","SpriteStart:\t\t\t\t\t\t\t; 32 x : X, Y, tile, control"]
    limits = []
    for s in range(SPRITES):
        half = 4 * (1 << sizes[s])                                              # Half its width (and height)
        xmin,xmax = LEFT + half,RIGHT - half                                    # Where its centre can be
        ymin,ymax = TOP + half,BOTTOM - half
        limits.append((xmin,xmax,ymin,ymax))
        x,y = random.randint(xmin,xmax),random.randint(ymin,ymax)
        out.append("\tdb\t{0},{1},${2:02X},${3:02X}\t\t\t; {4}x".format(x,y,CHARACTERS + s % BALLS,sizes[s],1 << sizes[s]))
    out += ["","SpeedStart:\t\t\t\t\t\t\t; 32 x : X, Y speeds ; X least, most + 1 ; Y least, most + 1"]
    for s in range(SPRITES):
        dx = random.choice([-3,-2,-1,1,2,3])
        dy = random.choice([-3,-2,-1,1,2,3])
        xmin,xmax,ymin,ymax = limits[s]
        out.append("\tdb\t{0},{1},{2},{3},{4},{5}".format(dx & 0xFF,dy & 0xFF,xmin,xmax + 1,ymin,ymax + 1))
    open(sys.argv[2],"w").write("\n".join(out) + "\n")

main()
