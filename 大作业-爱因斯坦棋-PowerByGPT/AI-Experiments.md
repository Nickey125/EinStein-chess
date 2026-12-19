# PowerByGPT 模式 4 实验记录

本次由 ChatGPT Codex 辅助设计并生成局面特征、小型神经网络、数据生成与训练程序、对战测试程序和模式 4 接入代码，模型参数由本地程序训练产生。沿用项目已有的规则、走法生成、竞速表和期望搜索。提交时请结合自己的实际贡献说明分工。

## 运行方式

Visual Studio 选择 Release x64。本地新局默认蓝方使用模式 4。aiProgramByGPT2.cpp 在搜索叶节点调用 features.inc 与 weights.inc。模型直接编译进程序，无需加载外部参数。根节点仍先判断到达终点或吃光对手。定义 EINSTEIN_BASELINE 可以恢复旧版评估。训练与测试程序各自独立编译，未加入游戏的编译单元。

## 训练与验证

随机布局，旧模型短搜索加探索，4 万盘共 666671 个掷骰前局面。用最终胜负作为当前行动方的 ±1 标签。最后 40000 个局面用于选择参数，其余用于训练。单隐层 16 个 ReLU 单元，通过 tanh 输出估值，另有竞速估值直连。每枚棋子只编码路线表中第一个可吃的对手，深层搜索仍枚举所有合法走法。第 17 轮验证均方误差为 0.867243，纯竞速为 0.946909。验证集用于选轮次，不能视作独立测试。

每组使用相同随机初始布局和按半回合预先生成的骰序，交换双方引擎。每个线程独立复用置换表。每步检查走法合法性和有立即获胜走法时是否选中。以下两次实验使用相同种子，数据不应相加。

| 条件 | 新版执红胜 | 新版执蓝胜 | 总胜率 | 每组双胜 / 各胜一局 / 双负 |
| --- | --- | --- | --- | --- |
| 根走法后再搜两步 | 1181/2000 | 1004/2000 | 2185/4000 | 468 / 1249 / 283 |
| 每步 8 ms | 227/400 | 191/400 | 418/800 | 74 / 270 / 56 |

短时等时测试仅有 130 组分出高下，优势尚不确定。两项对局测试均使用 2^17 项置换表。默认配置 2^22 项，单线程表约 64 MiB。本机六种开局骰点耗时 700.02 至 700.11 ms，未在 Botzone 上测量。未修改相邻的 Botzone 入口工程。

## 复现

在本目录使用 VS 2022 x64 开发人员命令提示符。前两条编译及对应运行命令用于重新生成数据和覆盖模型，已有模型时可直接从对战测试开始。

~~~bat
if not exist x64 mkdir x64
set OPT=/std:c++17 /O2 /EHsc /I"..\大作业-爱因斯坦棋" /Fo:x64\
set RULES=Shared\game.cpp Shared\ai.cpp
cl %OPT% generate.cpp %RULES% /Fe:x64\generate.exe
x64\generate.exe
cl %OPT% train.cpp %RULES% /Fe:x64\train.exe
x64\train.exe
set MATCH=arena.cpp baseline.cpp aiProgramByGPT2.cpp %RULES%
cl %OPT% %MATCH% /DEINSTEIN_BITS=17 /DEINSTEIN_DEPTH=2 /Fe:x64\arena.exe
x64\arena.exe 500
cl %OPT% %MATCH% /DEINSTEIN_BITS=17 /DEINSTEIN_MS=8 /Fe:x64\timed.exe
x64\timed.exe 100
cl %OPT% %MATCH% /Fe:x64\bench.exe
x64\bench.exe
~~~

带参数时数字为每线程的换色组数。默认配置进行对局时请注意四线程并行运行两个引擎会分配约 512 MiB 置换表，仅用于本地测试。无参数只测新版六个开局骰点。

## Botzone 单文件与搜索实验

本轮由 ChatGPT Codex 生成协议适配、打包、布局扫描、可选剪枝和测试代码。协议依据 https://wiki.botzone.org.cn/index.php?title=EinStein 。Botzone.cpp 为 C++17 提交源码，使用平台 JsonCpp，内嵌模型。修改 botzone.inc、模型或引擎后用 python pack.py 重新生成。不要与本地游戏的 main 一起编译。VS x64 开发人员命令提示符中执行

~~~bat
python pack.py
cl /std:c++17 /O2 /EHsc /I"..\Botzone入口" Botzone.cpp /Fo:x64\Botzone.obj /Fe:x64\Botzone.exe
python testBot.py
~~~

本地 JsonCpp 头文件已包含实现。17 次独立进程调用包括双方布局、完整 11 步对局和 4 个缺号直接获胜测试，最长 0.7133 秒以内。未在线提交。

layouts.cpp 对双方各 720 种布局按六个对手样本搜索三层。定义 VERIFY_LAYOUT 后用 16 个样本搜索五层复核候选与编码 0。红 26 的均值 0.1358973，低于 0 的 0.1405124。蓝 602 的均值 -0.0884622，高于 0 的 -0.0942610。因此选红 0、蓝 602。以上为模型评分，无法直接推算胜率。

checkSearch.cpp 从 x64/games0.bin 取 600 个局面进行四层搜索。定义 EINSTEIN_PRUNE 启用期望下界剪枝。评分及精确解标记与关闭时逐项相同。节点从 12108538 降至 11614938。两轮耗时分别为关闭 1.523、2.011 秒，开启 1.523、2.358 秒。默认关闭。两个实验程序分别链接 Shared/ai.cpp 和 Shared/game.cpp，使用与训练程序相同的头文件路径。

## 第二代模型与推理加速

本轮由 ChatGPT Codex 编写搜索标注、训练、SSE2 推理及新旧版对照工具。保留 weightsV1.inc 快照。默认 weights.inc 仍为第一代，第二代为 weightsV2.inc。比赛版默认使用 SSE2，其他架构自动回退，定义 EINSTEIN_SCALAR 可关闭加速。

从第一代的四个自对弈文件各每三条取一条，按掷骰前的当前行动方视角计算期望。普通局面搜三步，双方合计至多五子时搜五步。共 222225 个局面，从第一代权重继续训练 32 轮。前 202225 个训练，后两组各 10000 个分别选择参数和评估。对深搜标签的均方误差从 0.02209170 降到 0.01452565。这些局面来自第一代自对弈语料，同局相邻样本有相关性，不能当作独立实战胜率。

| V2 挑战 V1 | 红胜 | 蓝胜 | 总胜率 | 换色双胜 / 各胜一盘 / 双负 |
|---|---|---|---|---|
| 根后两步 | 1692 | 1382 | 3074/6000 | 430 / 2214 / 356 |
| 每步 6 ms | 446 | 346 | 792/1600 | 93 / 606 / 101 |
| 每步 20 ms | 127 | 129 | 256/480 | 33 / 190 / 17 |

前两组共用部分种子，6 ms 测试在加入 SSE2 前完成。20 ms 使用新种子。均使用 2^18 项缓存，所有对局检查合法性及一步获胜。尚无 700 ms 大样本胜率。

600 个局面各搜四步共 12108538 个节点。三次交替计时中位数，V1 从 1.723 秒降至 1.254 秒，V2 从 1.663 秒降至 1.285 秒。各版本开启与关闭 SSE2 时评分和精确解标记的文件哈希相同。实际耗时依赖机器负载。

使用文首 OPT 和 RULES 变量并保留 games0.bin 至 games3.bin，以下命令重新生成标签与候选权重。固定深度可改用 /DEINSTEIN_DEPTH=2 替换时间宏，去掉种子参数回到默认 1753。

~~~bat
cl %OPT% label.cpp %RULES% /Fe:x64\label.exe
x64\label.exe
cl %OPT% distill.cpp %RULES% /Fe:x64\distill.exe
x64\distill.exe
cl %OPT% arena.cpp previous.cpp aiProgramByGPT2.cpp %RULES% /DEINSTEIN_V2 /DEINSTEIN_BITS=18 /DEINSTEIN_MS=20 /DARENA_SEED=73123 /Fe:x64\longer.exe
x64\longer.exe 60
python pack.py --v2
cl /std:c++17 /O2 /EHsc /I"..\Botzone入口" BotzoneV2.cpp /Fo:x64\BotzoneV2.obj /Fe:x64\BotzoneV2.exe
python testBot.py x64/BotzoneV2.exe
~~~

## 根节点排序和三子残局

由 ChatGPT Codex 生成 endgames.inc、checkEnd.cpp、classic.cpp，修改搜索、项目配置和打包脚本。模型权重保持不变。定义 EINSTEIN_CLASSIC 可关闭本轮新增功能。采用稳定排序，优先评估上轮冠军。超时时只有同层搜完冠军及至少一个挑战者，且挑战者严格更好，才更新选择。未完成的子树不会当作完整估值，但未搜索的候选仍有可能更好。

双方各剩一子时以行动方为红方进行旋转归一化，按两枚棋子的位置差逆推。二对一时始终让双子方位于左上出发的一侧。双子方存活编号有 15 种组合，单子方编号不影响选子。按需缓存，含到角、吃光和吃己子。每个线程首次触发时分配 2344620 字节。checkEnd.cpp 与深度 26 的原搜索对照 744672 次，包括两种行动方及两种朝向。单子编号取代表值，最大绝对差 2.38418579e-7，来自浮点运算。该数字是对照次数，包含对称局面。

| 新版对旧搜索 | 红胜 | 蓝胜 | 合计 | 双胜 / 各胜一盘 / 双负 |
|---|---|---|---|---|
| 每步 6 ms | 324 | 254 | 578/1120 | 32 / 514 / 14 |
| 每步 700 ms | 5 | 2 | 7/16 | 0 / 7 / 1 |

以上对战每步单线程，四组并行，各线程复用本地缓存。700 ms 样本少，不能确认线上胜率提升。两款打包源码在本地分别通过 23 和 17 次独立 JSON 调用。将父进程绑定单逻辑核心后启动默认比赛版，标准开局骰点 3 用时 713.6 ms，峰值工作集 69.36 MiB。三子样例红 1 在 (0,0)、红 5 在 (1,1)、蓝 6 在 (4,4)，红掷 3，用时 10.9 ms，峰值 7.58 MiB。仅为本机样例。

复用文首 OPT、RULES 变量。复现旧训练数据或搜索对照时也可添加 /DEINSTEIN_CLASSIC。

~~~bat
cl %OPT% checkEnd.cpp %RULES% /Fe:x64\checkEnd.exe
x64\checkEnd.exe
set DUEL=arena.cpp classic.cpp aiProgramByGPT2.cpp %RULES%
cl %OPT% %DUEL% /DEINSTEIN_BITS=18 /DEINSTEIN_MS=6 /DARENA_SEED=90876 /Fe:x64\newmatch.exe
x64\newmatch.exe 140
cl %OPT% %DUEL% /DARENA_SEED=55284 /Fe:x64\match700.exe
x64\match700.exe 2
~~~

## 第三代神经网络 V3

ChatGPT Codex 生成了新特征、训练与编码工具、集成及对照测试。模型保持单隐藏层，将 315×16 改为 511×32（含预留特征槽），共 16385 个参数。沿用竞速直连、SSE2 和三子残局求解。记录全部可吃目标、多个攻击者的骰点并集、同一枚棋子的多个可吃目标、一步获胜的骰点并集、前方矩形无敌子、所有出口被己方占用以及吃己子会增加多少可用骰点。前方矩形是几何特征，不是必胜判定。

generateV3.cpp 用第二代模型和随机探索生成 16000 盘、269615 个局面。按完整的新对局分为 14000 盘训练、1000 盘验证、1000 盘测试。教师搜索在剩余五子以内搜五步，其余搜三步。加入上一阶段 222225 个深搜局面后，训练/验证/测试各 458184、16741、16915 个局面。前 16 个隐藏单元继承 V2 的原始特征参数，其余随机初始化。32 轮选第 31 轮。V3 使用 V2 搜索值作为新数据标签，测试误差衡量对该教师的拟合程度，不能直接等同于真实胜率。

| 模型 | 测试集均方误差 |
|---|---:|
| V1 | 0.02060864 |
| V2 | 0.01575968 |
| V3 浮点 | 0.01040571 |
| V3 量化存储后 | 0.010406671 |

权重按统一比例量化成 16 位整数，启动时恢复浮点数。测试集输出最大绝对变化 0.000395238，所有测试局面均通过旋转换色特征一致性检查。

| V3 对手 | 条件 | 胜局 | 换色双胜 / 各胜一盘 / 双负 |
|---|---|---|---|
| V1 | 根后两步 | 1024/1920 | 171 / 682 / 107 |
| V2 | 根后两步 | 975/1920 | 112 / 751 / 97 |
| V1 | 6 ms | 432/840 | 56 / 320 / 44 |
| V2 | 6 ms | 420/840 | 34 / 352 / 34 |
| V1 | 700 ms | 8/16 | 0 / 8 / 0 |

每组换色使用相同布局和骰序。每个搜索单线程，对局工具四组并行并复用缓存。短时和固定深度使用 2^18 项，700 ms 对局使用默认 2^22 项。不同对手共用种子，避免将结果直接合并。700 ms 样本尚未显示优势。默认版保留 V1，V3 独立提供。

BotzoneV3.cpp 使用平台 JsonCpp，已通过本地 17 次独立 JSON 进程测试。绑定单逻辑核心的标准开局样例为 717.0 ms / 69.49 MiB，三子样例为 11.5 ms / 7.73 MiB。以上不是线上结果。VS 工程采用 /p:EinsteinV3=true 可将模式 4 切换到 V3，建议使用单独的 OutDir 和 IntDir。

### V3 复现

使用上文 OPT 和 RULES，预先保留 x64/deep0.bin 至 deep3.bin。若重新生产这些旧标签，请用 EINSTEIN_CLASSIC 编译旧生成器和标注程序。训练和编码会更新中间结果与第三代权重，已有 weightsV3.inc 时可直接从打包开始。

~~~bat
cl %OPT% generateV3.cpp %RULES% /Fe:x64\generateV3.exe
x64\generateV3.exe
cl %OPT% trainV3.cpp %RULES% /Fe:x64\trainV3.exe
x64\trainV3.exe
python encodeV3.py
cl %OPT% checkV3.cpp %RULES% /Fe:x64\checkV3.exe
x64\checkV3.exe
python pack.py --v3
cl /std:c++17 /O2 /EHsc /I"..\Botzone入口" BotzoneV3.cpp /Fo:x64\BotzoneV3.obj /Fe:x64\BotzoneV3.exe
python testBot.py x64/BotzoneV3.exe
set V3=arena.cpp previous.cpp aiProgramByGPT2.cpp %RULES% /DEINSTEIN_V3
cl %OPT% %V3% /DEINSTEIN_BITS=18 /DEINSTEIN_DEPTH=2 /DARENA_SEED=57201 /Fe:x64\v3fixed.exe
x64\v3fixed.exe 240
cl %OPT% %V3% /DEINSTEIN_BITS=18 /DEINSTEIN_MS=6 /DARENA_SEED=40612 /Fe:x64\v3short.exe
x64\v3short.exe 105
cl %OPT% %V3% /DARENA_SEED=43192 /Fe:x64\v3long.exe
x64\v3long.exe 2
~~~

将 previous.cpp 换为 previousV2.cpp 即可改为对战第二代。由于计时和 CPU 负载波动，限时结果会变化。

性能对照使用 checkSearch.cpp 分别定义 EINSTEIN_V1、EINSTEIN_V2、EINSTEIN_V3，各跑三次，600 个局面四层搜索均为 12100664 次调用。V1、V2、V3 中位用时分别为 1.098、1.116、1.628 秒。V3 比 V1 多耗时约 48.3%，包含特征构造与搜索开销。

## MCTS 模式 5 与对照实验

ChatGPT Codex 编写 aiMCTS.cpp、arenaMCTS.cpp、runMCTS.py 和模式 5 接入。模式 2 保持原有每个候选 1000 次独立模拟。模式 5 使用 UCT，探索系数 0.8，每个动作分别记录六种骰点后的子节点。每次扩展一个节点，优先直接取胜，模拟按前进、吃敌子、减少吃己子的权重随机采样，回传行动方胜负，最终选择访问次数最多的动作。模拟策略也与模式 2 不同，差距不能全部归因于树搜索。每次决策单线程，按需分配至多 393216 个决策节点，节点池约 73.5 MiB。VS Release x64 构建属性 /p:PlayMCTS=true 可令新局蓝方使用模式 5，缺省配置仍为模式 4。

| 左方对手 | 每步预算 | 左方红胜 | 左方蓝胜 | 左方总胜 | 左方双胜 / 各胜一盘 / 双负 |
|---|---|---|---|---|---|
| V3 对 MCTS | 各 700 ms | 15 | 21 | 36/64 | 9 / 18 / 5 |
| V3 对 MCTS | 各 2 ms | 579 | 493 | 1072/2000 | 228 / 616 / 156 |
| MCTS 对模式 2 | 2 ms 对每步每候选 1000 次 | 590 | 532 | 1122/2000 | 251 / 620 / 129 |
| V3 对模式 2 | 2 ms 对每步每候选 1000 次 | 618 | 538 | 1156/2000 | 274 / 608 / 118 |

开局和实战骰序按种子固定，每组交换双方。8 个独立进程并行，每场各引擎单线程。V3 在进程中复用置换表，MCTS 每步重建树。700 ms 组实际平均用时分别为 549.60 和 647.29 ms。短时组实际均值依次为 1.76/1.82、1.82/1.69、1.75/1.66 ms。模式 2 模拟内部使用随机种子，加上系统计时波动，重复实验结果会不同。限时组只有 32 对，不足以确定正式比赛胜率。测试程序检查每步合法性和两款搜索引擎的一步获胜选择。

使用上文 OPT 和 RULES 变量，在 VS x64 开发人员命令提示符中执行。runMCTS.py 参数依次是可执行文件的预算后缀、每进程换色组数和配对编号。

~~~bat
set UCT=arenaMCTS.cpp aiMCTS.cpp aiProgramByGPT2.cpp %RULES% /DEINSTEIN_V3
cl %OPT% %UCT% /DEINSTEIN_BITS=18 /DEINSTEIN_MS=2 /DARENA_SEED=205113 /Fe:x64\uct2.exe
python runMCTS.py 2 125 0
python runMCTS.py 2 125 1
python runMCTS.py 2 125 2
cl %OPT% %UCT% /DARENA_SEED=631215 /Fe:x64\uct700.exe
python runMCTS.py 700 4 0
~~~

## V3.1 搜索性能实验

本轮由 ChatGPT Codex 实现增量占位位图、邻接状态和骰点查询表、SSE2 输出计算、叶节点置换表预取、打包及对照工具。沿用 V3 原有 511×32 特征和权重，未重新训练。只增量维护棋盘占位，每个叶节点仍计算完整的隐藏层。两方占位图占 8 字节，缩小距离编码和存活掩码的存储类型后 Board 仍为 64 字节。预取仅提示处理器提前读取下一层缓存行，不改变置换表的内容和替换策略。非 SSE2 平台回退到标量路径。

### 验证与测量

- checkV31.cpp 在 269615 个局面逐项比较特征与评分，完全一致。另对 3275050 次走子用棋盘重建占位图并核对增量结果。
- 600 个局面四层搜索，2^22 项缓存，三次交替运行。V3 用时 1.754、1.788、1.759 秒，V3.1 禁用预取时 1.697、1.688、1.672 秒，开启预取时 1.231、1.232、1.237 秒。每次均为 12062413 次搜索调用，分数及精确解标志输出哈希一致。完整优化中位耗时降低 29.96%。测试复用缓存，不等同于平台每次独立启动。
- 单逻辑核心、独立进程、标准初始棋盘，逐一测试六个骰点各一次。700 ms 搜索预算下 V3 平均 4094208 次调用，V3.1 平均 4398592 次，增加 7.43%。调用包含置换表命中。两版均完成六层，六步选择一致。单文件 JSON 测试通过 17 次调用，独立测量骰点 3 含启动 711.43 ms，峰值工作集 69.50 MiB。三子样例 8.79 ms / 7.73 MiB。未在 Botzone 线上测量。
- 对战 V3，四个线程并行跑独立对局，每次决策单线程，均使用 64 MiB 缓存。每步 700 ms 时 V3.1 红胜 5、蓝胜 4，9/16，换色双胜 1 组、各胜一盘 7 组、双负 0 组。每步 4 ms 时红胜 366、蓝胜 277，643/1280，换色双胜 17 组、各胜一盘 609 组、双负 14 组。短时测试单次峰值 18.69 ms，受缓存首次分配和调度影响。没有足够证据证明棋力提升。

### 复现 V3.1

使用上文 OPT 和 RULES。VS 工程使用 /p:EinsteinV31=true，模式 4 选用 V3.1，原默认配置保持不变。生成比赛单文件只需已有的 V3 权重。benchV31.cpp 用于特征和网络分项计时，checkV31.cpp 需要四份 v3data 数据。probeV31.py 只在 Windows 本地生成诊断副本，使用第三个逻辑核心。

~~~bat
python pack.py --v31
cl /std:c++17 /O2 /EHsc /I"..\Botzone入口" BotzoneV31.cpp /Fo:x64\BotzoneV31.obj /Fe:x64\BotzoneV31.exe
python testBot.py x64/BotzoneV31.exe
cl %OPT% checkV31.cpp %RULES% /Fe:x64\checkV31.exe
x64\checkV31.exe
cl %OPT% checkSearch.cpp %RULES% /DEINSTEIN_BITS=22 /DEINSTEIN_V3 /Fe:x64\base.exe
cl %OPT% checkSearch.cpp %RULES% /DEINSTEIN_BITS=22 /DEINSTEIN_V31 /DNO_PREFETCH /Fe:x64\fast.exe
cl %OPT% checkSearch.cpp %RULES% /DEINSTEIN_BITS=22 /DEINSTEIN_V31 /Fe:x64\pref.exe
set MATCH31=arena.cpp previousV3.cpp aiProgramByGPT2.cpp %RULES% /DEINSTEIN_V31
cl %OPT% %MATCH31% /DARENA_SEED=87911 /Fe:x64\duel31.exe
x64\duel31.exe 2
cl %OPT% %MATCH31% /DEINSTEIN_MS=4 /DARENA_SEED=732112 /Fe:x64\quick31.exe
x64\quick31.exe 160
python probeV31.py
cl /std:c++17 /O2 /EHsc /I"..\Botzone入口" x64\probeV3.cpp /Fo:x64\probeV3.obj /Fe:x64\probeV3.exe
cl /std:c++17 /O2 /EHsc /I"..\Botzone入口" x64\probeV31.cpp /Fo:x64\probeV31.obj /Fe:x64\probeV31.exe
python probeV31.py run
~~~
## V3.2 选择性搜索实验

本轮由 ChatGPT Codex 编写 V3.2 选择性搜索、打包及长时对战工具。沿用 V3.1 权重、占位图、置换表预取、三子求解和 700 ms 搜索预算。V3.1 的独立源码仍保留。VS Release x64 设置 /p:EinsteinV32=true 后本地模式 4 启用 V3.2。

仅当双方合计至少七子且还需搜索至少两步，才在内部节点读取同一枚棋子各落点上一轮的缓存。只使用局面键、行动方和深度匹配的值。优先完整搜索此前最优的落点。其他落点必须为空格、走后离目标超过一步，并且上轮分值同时落后于上轮最佳及本轮已搜索最佳超过阈值，才跳过。剩余深度 2、3、4 及以上分别使用 0.085、0.055、0.035 的估值差。这些是实验参数，未按此次测试结果调参。根节点仍逐一比较候选，保留直接获胜优先。六种骰点概率不变。跳过的分支可能藏有好棋，所以只缓存为当前深度的估值，不视为完整残局解。

### 比赛规格测试

在 VS 2022 x64 开发人员 PowerShell 中执行。首次构建时生成两个诊断副本，仅在标准错误输出深度和调用次数。正式提交仅使用 BotzoneV32.cpp。测试时固定布局以控制变量，跳过布局策略对比，向每次新启动的 Bot 传入含双方布局编码的历史请求。一个进程只处理一步，启动后绑定单逻辑核心，记录从启动到退出耗时和 Windows 峰值工作集。峰值工作集是本机观测值，并未模拟平台的硬性内存隔离。程序每组完全结束后原子保存一份文件。若中断，在同一目录用同一组可执行文件重跑 coldArena.py 即可跳过已完成组。增大 --pairs 可继续扩展。重新编译后使用新的 --folder 以免混淆数据。

~~~powershell
.\build32.ps1
python testBot.py x64/BotzoneV32.exe
python coldArena.py --pairs 160 --workers 16 --seed 326071 --folder run32
python report32.py run32
python recheck32.py run32
~~~

本地实测结果保存在 matches32。report32.py 会根据布局和骰序回放每盘，检查行动方、合法性和终局；置信区间按换色组重采样。独立重跑超时动作只用于诊断，不改写原始比赛结果。对局中不重用跨步缓存，系统并行负载、缓存和计时误差仍会引起非确定性。

### 本轮实测与选择建议

| 批次 | V3.2 胜局 | 双胜 / 各胜一盘 / 双负 | 超时 V3.2 / V3.1 | 剔除含异常组后 |
|---|---|---|---|---|
| 主测试，16 路 | 162/320 | 8 / 146 / 6 | 3 / 10 | 147/298 |
| 降低并行度，8 路 | 32/64 | 0 / 32 / 0 | 0 / 0 | 32/64 |

主测试分组重采样区间 48.44% 至 53.12%，双侧配对符号检验 p=0.7905。主测试没有证据表明 V3.2 胜率更高。复测同时改变了随机种子和并行度，不据此断定超时的唯一原因。主测试的 13 个超时请求用非诊断版在相同核心串行重跑两次，修复复测脚本对空诊断流的处理后，26 次合法，最长 718.349 ms。原始判负全部保留。正式源码通过 testBot.py 的 11 步完整对局和额外测试，共 17 次独立调用。

主测试在双方首次走法分歧前（含当步）且均有层数记录的 2120 个局面中，V3.2 迭代层数更深 277 次，相同 1816 次，更浅 27 次。另用 compare32.cpp 每局面清空 2^18 项缓存，从深度 0 迭代至 4，对照 600 个固定局面，V3.1 和 V3.2 搜索调用分别为 13546828 与 9149135，减少 32.46%。其中 47 个局面评分变化，绝对差最大 0.00845534，164 个六子以内局面完全一致。评分变化只表示两个版本存在差异，未以最优解为参照。现保留 V3.1 和 V3.2 供选择，工程默认不切换。

复测命令如下。replay32.py 从实测目录生成离线 Replay32.html，可以按双胜、双负、走法分歧和异常筛选。主测试报告及棋谱在 matches32，补测在 matches32_low。

~~~powershell
python coldArena.py --pairs 32 --workers 8 --seed 203207 --folder run32_low
python report32.py run32_low
python recheck32.py run32_low
foreach ($v in 31,32) {
    cl.exe /nologo /std:c++17 /O2 /EHsc /I"..\大作业-爱因斯坦棋" /Fo:x64\ compare32.cpp Shared\ai.cpp Shared\game.cpp /DEINSTEIN_V$v /DEINSTEIN_BITS=18 /Fe:x64\compare$v.exe
    & ".\x64\compare$v.exe" | Set-Content "x64\compare$v.txt" -Encoding ascii
}
python compare32.py
~~~

## 2026-12-18 V4 Neural MCTS 与 GPU 训练

ChatGPT Codex 辅助设计并生成策略特征、训练与 DirectCompute 代码、PUCT 搜索及测试和打包改动。策略参数由本地训练产生。比赛端只使用单线程 C++，不需要显卡。默认版本保持原样。Visual Studio 用 /p:NeuralMCTS=true 构建时，模式 4 使用 aiNeural.cpp。

### 训练和推理

labelPolicy.cpp 从之前的 v3data0 至 v3data3 读取局面，每个局面抽一个骰点，排除直接胜利和单选局面。CPU 计算每个走法后再搜两步的期望值，用温度 0.05 的 softmax 生成标签。沿用原有整局划分，训练 217098、验证 15470、测试 15642 条。固定 V3 价值网络，策略网络为各候选共享的 12 输入（含常数）、8 ReLU、1 输出，共 104 个权重。策略用监督学习模仿搜索，未做自博弈强化学习。

RTX 5060 Laptop GPU 通过 DirectCompute 执行每批 4096 个局面的前向和反向传播。NumPy 负责梯度汇总、Adam 和验证，选验证交叉熵最低的权重。首批逐样本梯度与 CPU 最大绝对差 2.98e-7。24 轮训练循环初测 2.31 秒，NumPy CPU 对照 5.43 秒，另一次并行对战期间 GPU 用时 3.39 秒。计时不含标注、加载、设备初始化和最终测试。测试交叉熵 0.70361，策略首选与老师一致率 79.84%，直接按 V3 静态分排序为 80.15%。未证明策略先验本身有增益，后续需做相同搜索下的均匀先验消融。

搜索优先直接获胜，三子以内沿用精确求解。PUCT 用策略先验并混入 10% 均匀概率。行动后轮流展开六个骰点，从当前行动方角度对六个分支等权求均值，已解分支保留其精确值。未解根节点按访问次数选招。节点池最多 393216 个决策节点。

### 实测

| 对手 | 每步预算 | V4 胜局 | 胜率 | 测试方式 |
|---|---:|---:|---:|---|
| 模式 5 UCT | 5 ms | 560/1008 | 55.56% | 进程内换色，快速筛选 |
| 模式 5 UCT | 700 ms | 32/48 | 66.67% | 进程内换色，24 组，样本较少 |
| V3.2 | 700 ms | 47/96 | 48.96% | 每步冷启动，48 组，固定单逻辑核 |

V3.2 对局复核见 matches4/report.md。V4 最慢 808.2 ms，峰值工作集 120.38 MiB，707 次调用无超时和非法走子。按组重采样的 95% 区间 43.75% 到 53.13%，未证明超过 V3.2。随机布局由测试器指定，未测布局策略。不同预算使用不同种子，不能据此推断加时能提高多少胜率。这是本地模拟，未上传平台。

### 复现

在项目目录的 x64 Native Tools 命令提示符执行。需现有 v3data 文件、NumPy 和 Windows SDK。无 NVIDIA 显卡时可用 python trainPolicy.py --cpu 训练。复用现有 policyWeights.inc 时可从打包开始。更换二进制或重新对局时使用新目录。

~~~bat
set OPT=/nologo /std:c++17 /O2 /EHsc /I"..\大作业-爱因斯坦棋" /Fo:x64\
set RULES=Shared\ai.cpp Shared\game.cpp
cl %OPT% labelPolicy.cpp %RULES% /Fe:x64\labelPolicy.exe
x64\labelPolicy.exe
cl %OPT% /LD gpuPolicy.cpp /Fe:x64\gpuPolicy.dll
python trainPolicy.py
python trainPolicy.py --cpu --benchmark
python pack.py --v4
cl %OPT% /I"..\Botzone入口" BotzoneV4.cpp /Fe:x64\BotzoneV4.exe
cl %OPT% /I"..\Botzone入口" BotzoneV32.cpp /Fe:x64\BotzoneV32.exe
python testBot.py x64/BotzoneV4.exe
python coldArena.py --neural --pairs 48 --workers 8 --seed 404908 --folder repeat4
python report32.py repeat4
set DUEL=arenaMCTS.cpp aiMCTS.cpp aiNeural.cpp %RULES%
cl %OPT% %DUEL% /DEINSTEIN_MS=5 /DARENA_SEED=943700 /Fe:x64\uctV4_5.exe
python runMCTS.py V4_5 63 0
cl %OPT% %DUEL% /DEINSTEIN_MS=700 /DARENA_SEED=943920 /Fe:x64\uctV4_700.exe
python runMCTS.py V4_700 3 0
~~~
