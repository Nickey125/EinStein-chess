# [PowerByGPT] Keep competition stdout intact. Emit instrumentation only in test builds.
from pathlib import Path
for version in ("V31","V32"):
    src=Path("Botzone"+version+".cpp").read_text(encoding="utf-8-sig")
    assert src.count("        answer = moves[choice];")==1
    src=src.replace("int main(){","int main(){",1).replace("Put aiProgramByGPT2(const GameState& s) {","int completed=0; unsigned calls=0;\nPut aiProgramByGPT2(const GameState& s) {")
    src=src.replace("        answer = moves[choice];","        completed=depth+1; calls=search.nodes; answer = moves[choice];")
    src=src.replace("if (search.stopped) {","if (search.stopped) { calls=search.nodes;")
    src=src.replace("        if(!m.x1)return 1;",'        std::cerr<<completed<<" "<<calls<<"\\n";\n        if(!m.x1)return 1;')
    Path("x64/cold"+version+".cpp").write_text(src,encoding='utf-8-sig')
