"""Generate the embedded interpreter, board scripts and first-use SD library."""
from pathlib import Path
import runpy
import subprocess

Import("env")
root = Path(env.subst("$PROJECT_DIR"))
build = root / "build"
subprocess.run(["make", "-s", "-C", str(root / "vm")], check=True)
env.Append(CPPPATH=[str(root / "vm"), str(build), str(build / "mp"), str(build / "mp/port")])
env.BuildSources("$BUILD_DIR/micropython", str(build / "mp"))
library = root.parent
paths = runpy.run_path(str(root / "catalog.py"))["card_files"]()
def literal(blob):
    return ",".join(map(str, blob))
with (build / "assets.h").open("w") as out:
    for symbol, path in [("basic_source", library / "microTRS-80/main.py"), ("board_source", root / "reader.py")]:
        out.write('static const char ' + symbol + '[] = R"TRS80(' + path.read_text() + ')TRS80";\n')
    font = runpy.run_path(str(library / "microTRS-80/font5x8.py"))["FONT"]
    out.write("static const unsigned char glyphs[][5] = {" +
              ",".join("{" + literal(font.get(chr(i), [0]*5)) + "}" for i in range(32,127)) + "};\n")
    for i, (p, old_digest) in enumerate(paths):
        out.write("static const unsigned char file%d[] = {%s};\n" % (i, literal(p.read_bytes())))
        if old_digest:
            out.write("static const unsigned char previous%d[] = {%s};\n" % (i, literal(old_digest)))
    out.write("static const struct {const char *name; const unsigned char *data; size_t len; const unsigned char *previous;} seeds[] = {\n")
    for i, (p, old_digest) in enumerate(paths):
        out.write('{"%s",file%d,sizeof(file%d),%s},\n' % (p.name, i, i, "previous%d" % i if old_digest else "nullptr"))
    out.write("};\n")
