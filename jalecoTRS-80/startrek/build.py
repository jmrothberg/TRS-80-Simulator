"""Tokenize the shared Star Trek listing and link it with 6502 BASIC and the NES bridge."""
import argparse
import json
from pathlib import Path
import re
import runpy
import subprocess

HERE = Path(__file__).resolve().parent
OUT = HERE.parent / "build" / "startrek"
ROOT = HERE.parents[1]
REV = "2a0bc2fe0db13f8cf1b5c40b1d5617263cdb9cb4"
TOKENS = ("END FOR NEXT DATA INPUT DIM READ LET GOTO RUN IF RESTORE GOSUB RETURN REM STOP "
          "ON NULL WAIT LOAD SAVE DEF POKE PRINT CONT LIST CLEAR NEW TAB( TO FN SPC( THEN "
          "NOT STEP + - * / ^ AND OR > = < SGN INT ABS USR FRE POS SQR RND LOG EXP COS SIN "
          "TAN ATN PEEK LEN STR$ VAL ASC CHR$ LEFT$ RIGHT$ MID$").split()
TOKEN = {word: 128+i for i, word in enumerate(TOKENS)}
WORDS = sorted(TOKENS, key=len, reverse=True)

# Screen presentation changes. Game rules and subroutines come from the shared listing.
LAYOUT = {
    220: None, 221: None, 222: None, 223: None, 224: None, 225: None,
    226: None, 227: None,
    260: 'CLEAR',  # The runtime reserves all cartridge work RAM for BASIC.
    2060: 'GOSUB 9760',
    2300: None, 4760: 'REM TORPEDO COURSE PICKER',
    2355: 'PRINT X$',  # Hand BASIC's current warp limit to the keypad.
    2360: 'INPUT W1:IF D(1)<0 AND W1>.2 THEN 2470',
    4232: None, 4234: None, 4236: None,  # The controller draws the compass on demand.
    1460: None, 1470: 'PRINT "ENTERING ";G2$:GOTO 1500',
    1490: 'PRINT "ENTERING ";G2$',
    6770: 'PRINT "     1 2 3 4 5 6 7 8"', 6775: None,
    6790: 'PRINT STR$(I);"   ";',
    6820: 'FOR J=(I-1)*24+1 TO (I-1)*24+22 STEP 3:PRINT MID$(Q$,J,3);" ";:NEXT J',
    6830: 'PRINT', 7260: 'NEXT I',
    7261: 'PRINT "DATE";INT(T*10)*.1;"  ";C$:PRINT "QUAD";Q1;",";Q2;"   SECTOR";S1;",";S2',
    7262: 'PRINT "TORPEDOES";INT(P);"  SHIELDS";INT(S)',
    7264: 'PRINT "ENERGY";INT(E+S);"  KLINGONS";INT(K9)',
    # A spent torpedo that finds an unknown contact follows the normal miss path.
    5280: 'A$=">!<":Z1=X:Z2=Y:GOSUB 8830:IF Z3=0 THEN 5490',
    4030: 'PRINT "LONG RANGE SCAN   Q";Q1;",";Q2:PRINT "DIGITS: KLINGONS/BASES/STARS"',
    7360: 'PRINT "LIBRARY COMPUTER ONLINE":GOTO 7320',
    7544: 'PRINT "GALACTIC RECORD   Q";Q1;",";Q2:PRINT "... = UNSCANNED"',
    7550: 'IF H8=0 THEN PRINT "ROW   WEST / EAST":GOTO 7560',
    7552: 'PRINT "    1  2  3  4  5  6  7  8"', 7560: 'O1$=""',
    7630: 'FOR J=1 TO 8:IF Z(I,J)=0 THEN PRINT "...";:GOTO 7720',
    8270: 'IF A=0 THEN PRINT "SAME POSITION":GOTO 8460',
    7740: 'Z4=I:Z5=1:GOSUB 9030:PRINT " ";G2$;',
    7800: 'Z5=5:GOSUB 9030:PRINT " / ";G2$;',
}
for number in (6850, 6900, 6960, 7020, 7070, 7120, 7180, 7240):
    LAYOUT[number] = None


def tokenize(text):
    result = bytearray()
    while text:
        if text[0] == '"':
            end = text.find('"', 1)
            end = len(text) if end < 0 else end+1
            result.extend(text[:end].encode("ascii"))
            text = text[end:]
            continue
        word = next((w for w in WORDS if text.startswith(w)), None)
        if word:
            result.append(TOKEN[word])
            if word == "REM":
                break
            text = text[len(word):]
        else:
            result.append(ord(text[0]))
            text = text[1:]
    return result


def listing():
    image = bytearray()
    source = ROOT / "einkTRS-80/fpga_storage/STARTREK.bas"
    # Deliver current game state to the NES display without invoking the SRS
    # routine (which can dock the ship and change shields, fuel and torpedoes).
    display_state = [
        "9760 PRINT",
        '9770 IF D(2)>=0 THEN PRINT Q$',
        '9780 PRINT "DATE";INT(T*10)*.1;"  ";C$',
        '9790 PRINT "QUAD";Q1;",";Q2;"   SECTOR";S1;",";S2',
        '9800 PRINT "TORPEDOES";INT(P);"  SHIELDS";INT(S)',
        '9810 PRINT "ENERGY";INT(E+S);"  KLINGONS";INT(K9)',
        "9820 RETURN",
    ]
    program = {}
    for line in source.read_text().splitlines() + display_state:
        number, text = line.split(" ", 1)
        program[int(number)] = text
    program.update(LAYOUT)
    for number, text in sorted(program.items()):
        if text is None:
            continue
        # RND(0) returns a fresh fraction in Level II. OSI uses RND(1).
        if not text.startswith("REM"):
            text = text.replace("RND(0)", "RND(1)")
        code = tokenize(text)
        nxt = 0x8001 + len(image) + 5 + len(code)
        image.extend(nxt.to_bytes(2, "little") + number.to_bytes(2, "little") + code + b"\0")
    return image + b"\0\0"


def font():
    glyphs = runpy.run_path(str(ROOT / "microTRS-80/font5x8.py"))["FONT"]
    patterns = []
    for i in range(256):
        cols = glyphs.get(chr(i & 127), (0,)*5)
        rows = [sum(((c >> y) & 1) << (6-x) for x,c in enumerate(cols)) for y in range(8)]
        patterns.append(bytes(rows)+bytes(8) if i < 128 else bytes(8)+bytes(rows))
    # Five-column, seven-pixel letterforms keep digits and abbreviations distinct.
    letters = [
        "7e1111117e","7f49494936","3e41414122","7f4141221c","7f49494941",
        "7f09090901","3e4149497a","7f0808087f","00417f4100","204040403f",
        "7f08142241","7f40404040","7f020c027f","7f0408107f","3e4141413e",
        "7f09090906","3e4151215e","7f09192946","2649494932","01017f0101",
        "3f4040403f","1f2040201f","3f4038403f","6314081463","0708700807",
        "6151494543","3e5149453e","00427f4000","4261514946","2141454b31",
        "1814127f10","2745454539","3c4a494930","0171090503","3649494936",
        "064949291e",
    ]
    for ch,hex_columns in zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789",letters):
        cols=bytes.fromhex(hex_columns)
        rows=bytes(sum(((col>>y)&1)<<(6-x) for x,col in enumerate(cols)) for y in range(8))
        for tile in (ord(ch),ord(ch)+128):
            patterns[tile] = rows+bytes(8) if tile<128 else bytes(8)+rows
    # Monochrome sprite silhouettes. The bridge assigns each contact its own palette.
    for index, rows, color in [(1,[0,24,126,219,24,60,36,0],2),
                               (2,[0,66,36,126,24,60,66,0],3),
                               (3,[24,60,24,126,126,24,60,0],2),
                               (4,[16,16,254,124,56,108,68,0],3)]:
        patterns[index] = (bytes(rows) if color & 1 else bytes(8)) + (bytes(rows) if color & 2 else bytes(8))
    return b"".join(patterns).ljust(8192, b"\0")


def prepare_interpreter(out, upstream):
    out.mkdir(parents=True, exist_ok=True)
    if upstream is None:
        upstream = out / "msbasic"
        if not upstream.exists():
            subprocess.run(["git","clone","https://github.com/mist64/msbasic",upstream],check=True)
            subprocess.run(["git","-C",upstream,"checkout","--detach",REV],check=True)
    rev = subprocess.check_output(["git","-C",upstream,"rev-parse","HEAD"],text=True).strip()
    if rev != REV:
        raise ValueError("Use the documented msbasic revision "+REV)
    stage = out / "interpreter"
    stage.mkdir(exist_ok=True)
    for src in upstream.glob("*.s"):
        s = src.read_text()
        s = s.replace('.segment "VECTORS"', '.segment "BASICVEC"').replace('.segment "HEADER"', '.segment "BASICHEADER"')
        if src.name == "zeropage.s":
            s = s.replace(".zeropage", '.segment "BASICZP": zeropage')
        if src.name == "program.s":
            s = s.replace("RESTART:\n", "RESTART:\n        jmp finish\n")
        (stage / src.name).write_text(s)
    return stage


def build(upstream):
    stage = prepare_interpreter(OUT, upstream)
    source = (ROOT / "einkTRS-80/fpga_storage/STARTREK.bas").read_text()
    art = re.findall(r'^22[1-5] PRINT"(.*)"', source, re.M)
    assert len(art) == 5
    indent = min(len(row)-len(row.lstrip()) for row in art)
    art = [row[indent:] for row in art]
    assert max(map(len,art)) <= 32
    (OUT/"ship.h").write_text("static const char *const ship[] = {" +
                              ", ".join(map(json.dumps, art)) + "};\n")
    compass = re.findall(r'^42(?:32|34|36) PRINT "([1-8* ]+)"',source,re.M)
    layout = "".join("".join(row.split()) for row in compass)
    if len(compass)!=3 or len(layout)!=9 or layout[4]!="*" or set(layout)!=set("12345678*"):
        raise ValueError("Unexpected course diagram in STARTREK.bas")
    (OUT/"compass.h").write_text("static const char headings[]="+json.dumps(layout)+";\n")
    (OUT/"listing.bin").write_bytes(listing())
    (OUT/"trek.chr").write_bytes(font())
    def run(args):
        subprocess.run(args,cwd=OUT,check=True)
    run(["ca65","-D","osi=1","-I",stage,"--bin-include-dir",".","-o","runtime.o",HERE/"runtime.s"])
    run(["ca65","-D","TREK=1","--bin-include-dir",".","-o","console.o",HERE.parent/"console.s"])
    run(["cl65","-t","none","-O","-I",".","-c","-o","ui.o",HERE/"ui.c"])
    rom = OUT.parent / "STARTREK.NES"
    run(["cl65","-t","none","-C",HERE/"trek.cfg","-Ln","labels.txt","-m","map.txt",
         "-o",rom,"runtime.o","console.o","ui.o"])
    # Validate the token numbers against the actual interpreter keyword table.
    labels = (OUT/"labels.txt").read_text()
    addr = int(re.search(r"al (\w+) \.TOKEN_NAME_TABLE",labels)[1],16)
    table = b"".join(w[:-1].encode()+bytes([ord(w[-1])|128]) for w in TOKENS)
    with rom.open("rb") as f:
        f.seek(16 + addr - 0x8000)
        assert f.read(len(table)) == table
    runpy.run_path(str(HERE.parent / "build.py"))["package_ky"](rom)
    print(rom, rom.with_suffix(".zip"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--msbasic",type=Path)
    build(parser.parse_args().msbasic)
