# V4.1 混合搜索候选版

由 ChatGPT Codex 辅助实现、打包和测试。所有源码和实验位于 PowerByGPT 的 Hybrid41 目录。未改原项目，未在线提交。

## 两个入口

- BotzoneV41.cpp 是独立比赛文件，保留红 604、蓝 108 和每步 700 ms 搜索预算。使用平台 JSON 头文件，CPU 单线程推理。
- aiV41.cpp 是本地模块，包含相同权重。它需要项目的 ai.h、game.h，以及原有的 haswin 和 generateAllPut。调用前须保证骰点 1～6、局面未结束、ifOnBoard 与棋盘一致。开局由本地项目控制，模块只选走法。

## 手动接入当前主项目

已在临时副本用 MSVC x64 /O2 编译链接，未改主项目。保留原 0～5 模式，使用 6 作为新选项。

1. 把 aiV41.cpp 复制到 ai.cpp 旁，在 VS 通过“添加 → 现有项”加入。不要加入 BotzoneV41.cpp 或测试源码，不要 include cpp。
2. 在 ai.h 的 aiV4 声明旁添加下列声明。

~~~cpp
Put aiV41(const GameState& gamestate);
~~~

3. 在 ai.cpp 的 ai() 中保留一步必胜检测。在 mode == 5 分支旁，逐个走法打分之前加入下列分支。

~~~cpp
if (mode == 6) return aiV41(gamestate);
~~~

4. 在 main.cpp 中把 playerName[6] 扩为 playerName[7]，在最后添加 "Hybrid V4.1"。只把列出玩家类型的循环上限从 5 改成 6，将选择玩家类型的 readOption(5) 改为 readOption(6)。棋盘的五行五列循环保持不变。
5. 在 save.cpp 的 loadGame 中将 temp.aiSide[i] > 5 改为 temp.aiSide[i] > 6。旧存档可读，原版不能识别含模式 6 的新存档。先备份存档再试。
6. 重新生成 Release x64，分别试 4 对 6、6 对 4，测试存读档。此轮只验证主项目副本能编译链接，没有操作交互菜单。

## 技术和验证

- 7～12 子用 Neural MCTS。用棋盘、当前行动方和等价骰点构成完整键，哈希冲突只替换索引。能选择相同棋子的骰点共享决策节点，回传仍保留六个等概率槽。最多 507904 个决策节点。六种首骰的单次诊断共约 41.4% 的扩展查找复用已有节点，不能等同于速度或胜率提升。
- 5～6 子使用 V3.2 迭代加深期望搜索。4 子用位置和行动方索引按需精确求解，发生吃子后切入三子求解器。根节点有一步必胜时直接选择。超时则保留完整算完的候选，若尚无候选完成则用首个合法走法。3 子以内沿用原有残局算法。
- check.cpp 采用独立的逐骰点递归，以本地规则执行走法，不调用引擎残局表作为参考。随机生成 120 个四子局面，覆盖双方棋子数量为 1:3、2:2、3:1，两个行动方共 240 个期望值和 1440 个带骰决策均通过，参考搜索共缓存 253914 项。样本内单次四子求值最长 3.454 ms，不含进程启动。未穷举所有四子局面。
- 5 ms 快筛 1000 组换色共 2000 局，V4.1 赢 999 局。该快筛共享进程和 V3.2 缓存，只用于回归。比赛规格测试由 match.py 启动独立进程，700 ms 搜索，按 1 s 墙钟和 256 MiB 峰值工作集判负。每盘固定一个逻辑核，共 8 盘并行，同组同骰序换色。固定布局组由裁判指定 604/108，随机组双方均匀随机布局。report.py 对逐手合法性、一步获胜和终局复核，按整组重采样 10000 次。

## 复现

在 PowerByGPT 根目录的 VS 2022 x64 原生工具命令提示符运行。pack41.py 从保留的 V3.2 单文件、策略权重、tree.inc 和 dispatch.inc 生成两个入口。打包和编译会覆盖对应生成物。重测前保留旧记录并更改 match.py 的输出目录，已有结果目录会校验二进制摘要和种子并跳过完成组。

~~~bat
python Hybrid41/pack41.py
set OPT=/nologo /std:c++17 /O2 /EHsc /I"..\大作业-爱因斯坦棋" /Fo:x64\
cl %OPT% /I"..\Botzone入口" Hybrid41\BotzoneV41.cpp /Fe:x64\BotzoneV41.exe
cl %OPT% /I"..\Botzone入口" OpeningLab\BotzoneV32_R604B108.cpp /Fe:x64\BotzoneV32_R604B108.exe
python OpeningLab/verify.py x64/BotzoneV41.exe
cl %OPT% Hybrid41\check.cpp Shared\game.cpp Shared\ai.cpp /Fe:x64\check41.exe
x64\check41.exe
cl %OPT% /I"..\Botzone入口" Hybrid41\BotzoneV41.cpp /DHYBRID_STATS /Fe:x64\stats41.exe
python Hybrid41/profile.py
python Hybrid41/match.py
python Hybrid41/report.py
~~~

## 700 ms 冷启动结果

| 使用布局 | V4.1 胜局 | 胜率 | 双胜 / 各一胜 / 双负 |
|---|---:|---:|---:|
| 604 / 108 | 34 / 64 | 53.13% | 2 / 30 / 0 |
| 随机 | 31 / 64 | 48.44% | 2 / 27 / 3 |
| 合计 | 65 / 128 | 50.78% | 4 / 57 / 3 |

整组重采样的 95% 区间为 46.88%～54.69%。V4.1 执红 32 胜、执蓝 33 胜。114 局到角、14 局吃光，双方均无超时、超内存和非法走法。固定布局只多赢两个换色组，不足以证明超过 V3.2。

| 引擎 | 走子请求 | 平均 ms | P99 ms | 最大 ms | 峰值工作集 MiB |
|---|---:|---:|---:|---:|---:|
| V3.2 | 1021 | 579.03 | 741.85 | 851.90 | 71.82 |
| V4.1 | 1022 | 579.68 | 737.74 | 833.57 | 90.37 |

两局首处分歧前（含分歧当步）的 25 个相同四子局面中，V3.2 平均 42.37 ms，V4.1 平均 23.31 ms。该差异包含启动和缓存初始化开销，不能直接推断整局棋力提升。
