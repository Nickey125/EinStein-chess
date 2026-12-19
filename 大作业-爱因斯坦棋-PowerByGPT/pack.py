from pathlib import Path
import argparse
parser=argparse.ArgumentParser()
version=parser.add_mutually_exclusive_group()
version.add_argument("--v2",action="store_true")
version.add_argument("--v3",action="store_true")
version.add_argument("--v31",action="store_true")
version.add_argument("--v32",action="store_true")
version.add_argument("--v4",action="store_true")
args=parser.parse_args()
if args.v4:
    args.v31=True
if args.v32:
    args.v31=True
base=Path(__file__).resolve().parent
def read(name):
    return (base/name).read_text(encoding="utf-8-sig")
head,main=read("botzone.inc").split("int main()",1)
source=read("aiProgramByGPT2.cpp").replace('#include "ai.h"',head)
# Strip all training and model selection switches from the submission.
start=source.index("#if defined(EINSTEIN_V31)")
end=source.index("#ifndef EINSTEIN_CLASSIC",start)
suffix="V3" if args.v3 or args.v31 else "V2" if args.v2 else ""
features=read("featuresV31.inc" if args.v31 else "featuresV3.inc" if args.v3 else "features.inc")
source=source[:start]+features+'\n'+read("weights"+suffix+".inc")+'\n#endif\n'+source[end:]
source=source.replace('#include "endgames.inc"',read("endgames.inc"))
if args.v31:
    source="#define EINSTEIN_V31\n"+source
    suffix="V31"
if args.v32:
    source="#define EINSTEIN_V32\n"+source
    suffix="V32"
if args.v4:
    source=source[:source.index("struct Entry {")]+"}\n"
    source+="\n".join(read(name+".inc") for name in ("policy","policyWeights","neural"))
    suffix="V4"
(base/("Botzone"+suffix+".cpp")).write_text(source+"\nint main()"+main,encoding="utf-8-sig",newline="\n")
