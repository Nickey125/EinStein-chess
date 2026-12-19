from pathlib import Path
p=Path('V5')
s=Path('gpuPolicy.cpp').read_text(encoding='utf-8-sig')
s=s[:s.index('RWStructuredBuffer')]+(p/'policy.hlsl').read_text()+s[s.index(')";'):]
s=s.replace('80*batch,104,104*batch','200*batch,1056,1056*(batch/8)').replace('104*batch*4','1056*(batch/8)*4').replace('batch*104*4','1056*(batch/8)*4').replace('batch/64','batch/8').replace('Each lane differentiates one position.', 'Each lane differentiates one hidden unit.')
(p/'gpu.cpp').write_text(s,encoding='utf-8-sig')

