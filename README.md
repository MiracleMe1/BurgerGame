# Make a Million Burgers!

一个海底厨房里的第一人称单机增量游戏。目标是卖出 500 个汉堡。保留原工程名 BurgerGame，技术入口为 BurgerGame.uproject。

![中火三次翻面，两次暴击后售价 16 金币](Docs/Screenshots/BurgerCrust.png)

|[进冷库取肉](Docs/Screenshots/BurgerColdOpen.png)|[抓住翻面节点](Docs/Screenshots/BurgerReady.png)|[逐层拼装](Docs/Screenshots/BurgerAssembly.png)|[端到出餐口](Docs/Screenshots/BurgerServe.png)|
|---|---|---|---|
|![冷库](Docs/Screenshots/BurgerColdOpen.png)|![翻面](Docs/Screenshots/BurgerReady.png)|![拼装](Docs/Screenshots/BurgerAssembly.png)|![出餐](Docs/Screenshots/BurgerServe.png)|

## 开始

仓库包含 UE 项目、模型源文件和游戏资产，生成的可执行程序、缓存及本地设置不提交。源码工作副本需 Windows x64、UE 5.8.x、VS C++ 桌面和游戏工具链、Windows SDK、PowerShell。编辑器内试玩可用 P 暂停。生成或编译前请保存并关闭同一项目的旧编辑器，避免 DLL 占用。

在根目录打开 PowerShell。可用环境变量 UE58_ROOT、忽略跟踪的 LocalEngine.txt 首行或每次传 -Root 指向含 Engine 文件夹的安装根。脚本也会尝试注册表、已有解决方案及默认安装位置。

```powershell
./Burger.ps1 Check
./Burger.ps1 Init
./Burger.ps1 Play
```

Init 先编译 Editor，再通过引擎 Python 命令行加载或创建并复查两图。项目地图资产在 Content/ProjectBurger/Maps 下，分别为 L_Kitchen.umap 和 L_PerformanceTest.umap。厨房场景已保存在地图中。性能图的压力测试对象在运行时生成。打开工程前若地图缺失，先运行 Init。首次 Cook 会编译模板的全套目标着色器，可能较慢。

## 在编辑器中查看和修改

1. 打开 BurgerGame.uproject，默认进入 L_Kitchen。也可以在内容浏览器打开 ProjectBurger → Maps → L_Kitchen。若视角卡在物体里，先保存并关闭编辑器，在项目根目录运行 `./Burger.ps1 Edit`，它会打开厨房并把视口移到烤架前。已在编辑器中时也可选中大纲中的 01_Grill，在视口按 F 聚焦。
2. 展开大纲的 Kitchen → Stations。01_Grill、02_Assembly、03_Stock、04_Sales、05_Upgrade 和 06_ColdRoom 分别是烤架、装配、库存、销售、升级和冷库。移动或旋转整个工位，冷库原点在门槛中央，装配台原点在砧板中央。请保留 Kitchen_Scenery 的 Fixtures 和 OrderSign 引用。Lights、Shell、Scenery 管理灯、围墙地面和装饰。
3. 在内容浏览器进入 ProjectBurger → UI，双击 WBP_HUD、WBP_Shop、WBP_Pause、WBP_Settings 或 WBP_Result，在「设计器」中编辑布局。保留 C++ 引用的控件名和类型，例如 SettingsButton、SensitivitySlider 和 Percent。运行时文本会刷新。
4. 点击顶部绿色播放按钮，游戏开始后才会显示网格、食材状态、锅铲和界面。编辑器试玩时按 P 暂停，Esc 可能结束试玩。按工具栏停止按钮回到编辑模式。已打包的程序需要重新打包才能包含后续编辑。

## 首局

WASD 移动，鼠标瞄准。按住左 Shift 起步冲刺 0.22 秒，随后保持快跑，松开恢复走路。冲刺冷却 1.25 秒。

1. 找到烤炉左侧的雪花冷库 COLD ROOM。按 E 开门，走进去瞄准红色肉饼架，再按 E 取肉。出库后门自动关闭。
2. 瞄准 GRILL 正面任一旋钮，向上滚动或点左键加火，向下滚动或点右键降火。三个旋钮联动，默认中火。
3. 瞄准空格按 E 下肉，立即开始煎制。按住右键压肉，松开停压。左键翻面，落地后可以继续按压和翻面。每面分开累计受热与按压时间。腾空暂停加热，翻面、移开准星或打开菜单时停止按压。
4. 尝试中火，正反面各压约半秒，在熟度 20%、40%、60% 时各翻一次，到 80% 时可继续翻面争取暴击，也可按 E 出锅。
5. 到 STACK，按金边提示用 E 依次放入底包、肉饼、芝士、生菜和顶包。再按 E 端起汉堡，走到红白条纹棚下的 SERVE 出餐口按 E 收款。手中多份按各自品质合计。
6. Tab 打开商店。20 金币的加宽锅铲开放四格，可批量取放、按压、翻面和收肉。60 金币的快速装配台解锁提交熟肉自动拼装。在 STOCK 按 E 取走成品，再送往出餐口。后期自动出餐机接管交付。

### 肉饼品质

右侧面板显示当前肉饼，多格时瞄准查看。百分比是游戏数值。出锅时锁定品质，拼装按出锅顺序取肉。

|火力|熟度速度|脆壳速度|
|---|---:|---:|
|微火|35%|0%|
|小火|65%|35%|
|中火|100%|100%|
|大火|130%|170%|
|猛火|155%|235%|

中火每秒增加 20 点熟度和接触面 40 点脆壳进度。压肉使该面脆壳形成速度再提高 35%，同时加快肉汁流失。火力调整只影响之后的加热。脆壳进度过高会焦黑，实际脆壳品质随之下降。

- 熟度达到 80% 且两面各接触烤盘至少 0.25 秒才可出锅。熟度在 80%～94%、双面脆壳均至少 85%、保留肉汁至少 65%、正反面分别累计按压至少 0.35 秒，各计 1 分。机器代为翻面或收肉不获得对应手动奖励。
- 绿区对应 20%、40%、60%、80% 熟度，窗口为目标前后各 4 个百分点。在窗口内手动翻面有 40% 概率暴击，成功加 1 分，同一块肉饼的每个节点仅判定一次。
- 0 至 4 分依次卖 5、6、8、10、12 金币，超过 4 分每分再加 2 金币，最高 20 金币。肉汁耗尽只卖基础价。

Esc 先关商店，否则暂停或继续，暂停和胜利页可重开。详细复核见 [操作清单](Docs/ACCEPTANCE.md)。

## 鼠标设置

按 P 或 Esc 打开暂停菜单，点击「设置」，拖动「鼠标灵敏度」滑块。100% 是原来的速度，可调范围为 10%～300%。水平和垂直视角速度同步变化，保留已翻转的 Y 轴。松开鼠标自动保存，点「恢复默认」回到 100%。按一次 P 返回暂停菜单，再按一次继续游戏。设置保存在各自运行目录的 Saved/Config/BurgerControls.ini。

## 构建与验证

|命令（均在根目录）|用途和输出|
|---|---|
|./Burger.ps1 Editor 或 Game|分别编译 Development Editor 和 Win64 游戏，输出在 Binaries/Win64|
|./Burger.ps1 Edit|打开已编译的编辑器，定位厨房全景，保留关卡布局和玩家出生点|
|./Burger.ps1 Maps|只运行生成器，须先成功编译 Editor，日志 Saved/Logs/Maps.log|
|./Burger.ps1 Test -Filter ProjectBurger.|编译并在厨房跑无渲染自动化，可改为 ProjectBurger.FullRun 等单项|
|./Burger.ps1 TestPerf -Filter ProjectBurger.World|性能图切档、清空和计数，无 GPU 结论|
|./Burger.ps1 Smoke|独立窗口检查冷库、旋钮、反复按压翻面、暴击、三次端餐出售和四连翻。截图在 Saved/Screenshots 下|
|./Burger.ps1 Perf -Tier 4|独立性能图，1–4 静态，5–7 动态，R 重置|
|./Burger.ps1 Bench|从第一档自动跑到第七档后退出。每档 5+30 秒，查 Saved/Logs/Bench1.log 的 BURGER_RESULT|
|./Burger.ps1 Package|预编 Editor，UAT BuildCookRun，Builds/Windows|
|./Burger.ps1 Packed 或 PackedPerf -Tier 7|启动打包厨房或性能图|
|./Burger.ps1 PackedSmoke|打包首轮验证。日志 Saved/Logs/PackedSmoke1.log|
|./Burger.ps1 PackedTest 或 PackedTestPerf|打包 Development 图形模式自动化|

自动化以 Saved/Automation/时间戳/index.json 为准，零通过或存在失败、未运行均返回错误。日志在 Saved/Logs，打包总日志在用户 AppData/Roaming/Unreal Engine/AutomationTool/Logs 对应引擎子目录。请按顺序执行，避免同时链接相同模块。出现 Live Coding 或文件被占用，保存并关闭旧窗口后重新 Init。Maps 复查已有布局和界面，保留手工修改。缺失的界面蓝图可重新生成。图形测量与局限见 [性能](Docs/PERFORMANCE.md) 和 [测试报告](TEST_REPORT.md)。
