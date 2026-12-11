"""Build the Midway campaign listing with the shared OSI BASIC cartridge runtime."""
import argparse
from pathlib import Path
import re
import runpy
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
TREK = HERE.parent / "startrek"
OUT = HERE.parent / "build" / "midway"
shared = runpy.run_path(str(TREK / "build.py"))
SOURCE = ROOT / "Basic_Code_Examples" / "Midway_Campaign_TRS80.bas"

# Each INPUT still reaches the original command handler. The NES interface
# supplies its text reply and draws the screen from a read-only state snapshot.
REPLACE = {
    37: 'GOTO 300',
    300: 'GOSUB 30000:INPUT A$',
    501: 'I=0:INPUT A$:IF A$="" THEN RETURN',
    601: 'INPUT A$:IF A$="" THEN 400',
    620: 'INPUT J:IF (J<0) OR (J>360) THEN 400',
    730: 'INPUT J,K,L:IF J<0 THEN 400',
    910: 'INPUT J:IF J<0 THEN 400', 911: 'X=I',
    1050: 'J=L:C=L:IF L>1 THEN GOSUB 30200:INPUT J',
    7001: 'PRINT "THE BATTLE IS OVER.":PRINT',
    7040: 'X=5:GOSUB 23000:IF J9>0 THEN PRINT N$;" HAS NOT FALLEN."',
    7041: 'IF J9=0 THEN PRINT N$;" HAS FALLEN."',
    7090: 'PRINT A$;" VICTORY":END',
    9700: 'RETURN', 14000: 'RETURN', 15000: 'RETURN', 16000: 'RETURN', 17000: 'RETURN',
    19000: 'RETURN', 19100: 'PRINT U$:RETURN', 19200: 'PRINT U$:RETURN',
    21000: 'RETURN', 29000: 'RETURN',
}
# Replace only the title, help and the TRS-80 screen-writing routines.
DISPLAY_RANGES = [(14,30), (9701,9780), (14001,15100), (16001,17100),
                  (19001,19099), (19101,19199), (19201,19299), (21001,21100),
                  (29001,29010)]
def listing():
    lines = {}
    for row in SOURCE.read_text().splitlines():
        n, text = row.split(" ", 1)
        n = int(n)
        if not any(a <= n <= b for a,b in DISPLAY_RANGES):
            lines[n] = text
    lines.update(REPLACE)
    for row in (HERE / "display.bas").read_text().splitlines():
        n, text = row.split(" ", 1)
        assert int(n) not in lines
        lines[int(n)] = text
    out = bytearray()
    for n, text in sorted(lines.items()):
        if not text.startswith("REM"):
            text = text.replace("RND(0)", "RND(1)")
        code = shared["tokenize"](text)
        nxt = 0x8001 + len(out) + len(code) + 5
        out += nxt.to_bytes(2, "little") + n.to_bytes(2, "little") + code + b"\0"
    return out + b"\0\0"

def tiles():
    font = bytearray(shared["font"]())
    for ch,tile in [(chr(65+i),128+i) for i in range(26)]+[(str(i),10+i) for i in range(10)]+[("?",20)]:
        rows=font[ord(ch)*16:ord(ch)*16+8]
        font[tile*16:tile*16+16]=rows+rows
    # Clear the Star Trek sprites. Each mark has its own silhouette or letter,
    # so contact identity survives a monochrome display.
    marks = {
        1: ([0,16,24,28,60,126,60,0],2),    # carrier A
        2: ([0,8,24,56,60,126,60,0],2),     # carrier B
        3: ([0,16,56,124,254,0,108,0],2),   # island
        4: ([0,16,48,16,16,16,56,0],3),
        5: ([0,56,68,8,16,32,124,0],3),
        6: ([0,124,8,48,8,68,56,0],3),
        7: ([0,0,0,16,56,16,0,0],1),       # shared position
        8: ([0,0,0,16,0,0,0,0],2),         # ocean
    }
    for i,(rows,color) in marks.items():
        font[i*16:i*16+16] = (bytes(rows) if color&1 else bytes(8)) + (bytes(rows) if color&2 else bytes(8))
    # Carrier silhouette in a 10 by 3 tile illustration.
    pixels = [[0]*80 for _ in range(24)]
    def bar(y,left,right,color):
        pixels[y][left:right]=[color]*(right-left)
    for y in range(24):
        if y==2: bar(y,47,49,1)
        if 3<=y<=8: bar(y,46,49,1)
        if y==4: bar(y,43,53,3)
        if 7<=y<=10: bar(y,42,54,1)
        if 10<=y<=12: bar(y,39,57,2)
        if 13<=y<=14: bar(y,5,76,1)
        if 15<=y<=18: bar(y,8+y-15,73-(y-15)*2,2)
        if y==19: bar(y,14,63,3)
        if y==21:
            for x in range(5,74,9): bar(y,x,x+4,2)
    for y in range(3):
        for x in range(10):
            tile=224+y*10+x
            font[tile*16:tile*16+16]=bytes(
                sum(((pixels[y*8+r][x*8+i]>>plane)&1)<<(7-i) for i in range(8))
                for plane in range(2) for r in range(8))
    return font

def build(upstream):
    stage = shared["prepare_interpreter"](OUT, upstream)
    (OUT/"listing.bin").write_bytes(listing())
    (OUT/"trek.chr").write_bytes(tiles())
    def run(*args):
        subprocess.run(args,cwd=OUT,check=True)
    run("ca65","-D","osi=1","-D","MIDWAY=1","-I",stage,"--bin-include-dir",".","-o","runtime.o",TREK/"runtime.s")
    run("ca65","-D","TREK=1","-D","MIDWAY=1","--bin-include-dir",".","-o","console.o",HERE.parent/"console.s")
    run("cl65","-t","none","-O","-I",".","-c","-o","ui.o",HERE/"ui.c")
    rom = OUT.parent/"MIDWAY.NES"
    run("cl65","-t","none","-C",HERE/"midway.cfg","-Ln","labels.txt","-m","map.txt",
        "-o",rom,"runtime.o","console.o","ui.o")
    # BASIC and the UI share the $8000 window. The CPU must be outside
    # that window when a controller or text callback changes its bank.
    labels = (OUT/"labels.txt").read_text()
    reset = int(re.search(r"al (\w+) \.reset$", labels, re.M)[1],16)
    if reset < 0xA000 or rom.stat().st_size != 16+65536+8192:
        raise ValueError("Unexpected MMC3 cartridge layout")
    runpy.run_path(str(HERE.parent/"build.py"))["package_ky"](rom)
    print(rom,rom.with_suffix(".zip"))

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--msbasic",type=Path)
    build(parser.parse_args().msbasic)
