from pathlib import Path
here=Path(__file__).resolve().parent
root=here.parent
def read(p):return p.read_text(encoding="utf-8-sig")
def write(p,s):p.write_text(s,encoding="utf-8-sig",newline="\n")
source,main=read(root/"OpeningLab/BotzoneV32_R604B108.cpp").split("int main()",1)
source=source.replace("Put aiProgramByGPT2(","Put search32(")
source+="\nnamespace {\n"+read(root/"policy.inc")+read(root/"policyWeights.inc")+"\n}\n"
source+=read(here/"tree.inc")+read(here/"dispatch.inc")
main=main.replace("aiProgramByGPT2(s)","aiV41(s)").replace("PowerByGPT layout experiment. Search and inference are unchanged.","PowerByGPT V4.1 + Opening V1")
write(here/"BotzoneV41.cpp",source+"\nint main()"+main)
local=source[:source.index("// [PowerByGPT] Botzone adapter")]+ '#include "ai.h"\n'+source[source.index("#include <algorithm>"):]
local=local.replace("Put search32(","static Put search32(").replace("Put search41(","static Put search41(")
write(here/"aiV41.cpp",local)
