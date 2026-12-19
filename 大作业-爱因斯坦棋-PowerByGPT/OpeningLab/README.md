# OpeningLab 开局筛选与对局验证

本轮由 ChatGPT Codex 辅助编写实验程序、打包脚本和记录。两个候选单文件都只改了 layout 阶段的应答，保留原有 700 ms 搜索和网络。未在线提交。基础策略为红 0、蓝 602，候选为红 604、蓝 108。布局编号沿用项目的零基字典序排列和 coldArena.py 的区域顺序。

## 如何选出候选

1. scan.cpp 使用 V3.1 的非选择性期望搜索，以红方掷骰前的视角计算 720 × 720 矩阵。二层、三层各评估 518400 组。二层均值最高的是红 602 和蓝 22，三层为红 604 和蓝 602。深度变化会影响排名。
2. screen.py 保留原有基准和不同深度的高分布局，按编号反转及对角线镜像分组选代表，双方各 48 种。这是缩小候选范围的启发式操作，网络本身未必满足对称性。
3. 48 × 48 矩阵在四层和五层各算一次。五层矩阵存在纯策略鞍点，红 604 这一行最低分和蓝 108 这一列最高分都是 0.099258，故该近似矩阵无需另求随机混合策略。结论只对这组候选和这个模型成立。六层再算两行两列，红 0 对蓝 602、108 分别为 0.073352、0.069727，红 604 对其分别为 0.093527、0.090078。这些数值不是实战胜率。
4. 走子改用 V3.2。先在深度 1、2 筛选 5 个红方和 4 个蓝方布局，分别跑 54000 和 36000 局，确定 604/108 后另用新种子检验。每组仅改变一方布局，对手为随机布局，骰子序列相同。每步核对走法和立即获胜。固定深度指根走法后的搜索上限，三子精确解算仍启用，缓存为每线程 2^18 项并复用。与冷启动程序不同，快速对局采用 Shared 中的走法顺序，且可能受缓存历史影响。
5. 直接对战时，第一盘红 604 对蓝 602，第二盘红 0 对蓝 108，共用同一骰序。两盘作为一个统计单位。所有对战均为 V3.2 对 V3.2。V4 仅验证接口。

## 独立随机对手复测

每行按同色、同一对手与骰序配对，胜率差的 95% 区间为配对差值的正态近似。红方与蓝方对应不同的对手样本，不能把两个胜率相加。

| 根后深度 | 每色组数 | 红 604 相对 0 的变化（百分点） | 蓝 108 相对 602 的变化（百分点） |
|---|---:|---:|---:|
| 3 初次验证 | 6000 | +0.33 ± 1.63 | +0.87 ± 1.54 |
| 2 扩大样本 | 40000 | +1.33 ± 0.64 | +1.20 ± 0.61 |
| 3 新种子 | 16000 | +0.76 ± 1.00 | +0.91 ± 0.96 |

冷启动只改变红方的实验由 cold.py 运行，蓝方随机。32 组中，红 0、红 604 各胜 19 盘，其中 8 组只赢旧布局、8 组只赢新布局。1036 次走子请求最慢 979.981 ms，没有异常判负。该实验通过测试器指定布局。整套新旧对战由 coldPair.py 直接读取双方程序的布局响应。每步新进程、单逻辑核，8 个对局并行，计入进程启动及 JSON 开销，超 1 秒或工作集超过 256 MiB 判负。两项都属于本机模拟。

## 复现

从 PowerByGPT 根目录运行，使用 VS 2022 x64 开发人员命令提示符、Python 和 NumPy。保留既有 x64/BotzoneV32.exe 作为基准。冷启动脚本会续跑并检查二进制摘要，重测可在脚本中另设输出目录。脚本会写入同名实验结果，重跑前请备份。

~~~bat
set OPT=/nologo /std:c++17 /O2 /EHsc /I"..\大作业-爱因斯坦棋" /Fo:x64\
set RULES=Shared\ai.cpp Shared\game.cpp
cl %OPT% OpeningLab\scan.cpp %RULES% /Fe:x64\scan.exe
x64\scan all all 2 OpeningLab/all.bin
x64\scan all all 3 OpeningLab/three.bin
python OpeningLab/screen.py
x64\scan OpeningLab/red.txt OpeningLab/blue.txt 4 OpeningLab/four.bin
x64\scan OpeningLab/red.txt OpeningLab/blue.txt 5 OpeningLab/five.bin
python OpeningLab/shortlist.py
x64\scan OpeningLab/redFinal.txt OpeningLab/blueFinal.txt 6 OpeningLab/six.bin
set DUEL=OpeningLab\duel.cpp %RULES% /DEINSTEIN_MS=10000
for %d in (1 2 3) do cl %OPT% %DUEL% /DEINSTEIN_DEPTH=%d /Fe:x64\duelD%d.exe
set SHORT=OpeningLab/redShort.txt OpeningLab/blueShort.txt
set FINAL=OpeningLab/redFinal.txt OpeningLab/blueFinal.txt
x64\duelD1 %SHORT% 6000 678120 OpeningLab/pilot.txt
x64\duelD2 %SHORT% 4000 789310 OpeningLab/second.txt
x64\duelD3 %FINAL% 6000 1965873 OpeningLab/confirm.txt
x64\duelD2 %FINAL% 40000 2218300 OpeningLab/large.txt
x64\duelD3 %FINAL% 16000 3100570 OpeningLab/deep.txt
python OpeningLab/stats.py Final large
python OpeningLab/stats.py Final deep
for %d in (2 3) do cl %OPT% %DUEL% /DOPENING_HEAD_TO_HEAD /DEINSTEIN_DEPTH=%d /Fe:x64\openingPair%d.exe
x64\openingPair2 30000 5550077 OpeningLab/pairs.txt
x64\openingPair3 15000 8110173 OpeningLab/pairs3.txt
python OpeningLab/package.py 604 108
for %v in (V32 V4) do cl %OPT% /I"..\Botzone入口" OpeningLab\Botzone%v_R604B108.cpp /Fe:x64\Botzone%v_R604B108.exe
for %v in (V32 V4) do python OpeningLab/verify.py x64/Botzone%v_R604B108.exe
python OpeningLab/cold.py
python OpeningLab/checkCold.py
python OpeningLab/coldPair.py
python OpeningLab/report.py
~~~
## 新旧布局直接交手结果

| 条件 | 新方案胜局 | 胜率 | 双胜 / 各赢一局 / 双负 | 按对局组估计的 95% 区间 |
|---|---:|---:|---:|---:|
| 根后 2 层 | 30343 / 60000 | 50.57% | 6726 / 16891 / 6383 | 50.20%～50.95% |
| 根后 3 层 | 15446 / 30000 | 51.49% | 3490 / 8466 / 3044 | 50.96%～52.01% |
| 700 ms 冷启动 | 36 / 64 | 56.25% | 10 / 16 / 6 | 44.00%～68.50% |

冷启动新方案执红 21/32、执蓝 15/32。新方案 502 次走子，峰值工作集 71.82 MiB。第 16 号组第 2 步出现 1073.448 ms 超时判负，原成绩保留。实验结束后在相同逻辑核串行复测五次，全部合法，最长 719.35 ms，无法确定首次超时的原因。使用 python OpeningLab/replay.py 可重放超时请求。两个候选单文件各通过 22 次接口调用，含开局和立即获胜检测。

建议优先试用 BotzoneV32_R604B108.cpp。独立的固定深度对战支持小幅提升，700 ms 结果不足以确认优势。区间使用组间标准误的正态近似，未覆盖对手差异、布局筛选偏差或计时环境差异。原有代码保持不变，V4 的棋力变化尚未单独验证。
