from pathlib import Path
base=Path(__file__).resolve().parent
source=(base/"BotzoneV5.cpp").read_text(encoding="utf-8-sig")
assert source.count("#define EINSTEIN_MS 700")==1
(base/"BotzoneV5_620.cpp").write_text(source.replace("#define EINSTEIN_MS 700","#define EINSTEIN_MS 620"),encoding="utf-8-sig",newline="\n")
