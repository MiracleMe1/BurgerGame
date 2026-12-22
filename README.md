# Make a Million Burgers!

一个海底厨房里的第一人称单机增量游戏。目标是卖出 500 个汉堡。保留原工程名 BurgerGame，技术入口为 BurgerGame.uproject。

## 开始

已有打包目录可双击 `Builds/Windows/BurgerGame.exe`。复制时保留整个 Windows 目录。源码工作副本需 Windows x64、UE 5.8.x、VS C++ 桌面和游戏工具链、Windows SDK、PowerShell。编辑器内试玩可用 P 暂停。生成或编译前请保存并关闭同一项目的旧编辑器，避免 DLL 占用。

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

WASD 移动，Shift 冲刺，鼠标瞄准。开局一次专注煎一块，升级加宽锅铲后开放四格。

1. 向烤炉左侧转身，找到带雪花标志的 COLD ROOM。瞄准门按 E，走进冷库，瞄准货架上的红色肉饼按 E 取一块。离开后双扇门会自动关闭。
2. 在 GRILL 瞄准中间按 E 下肉。按住左键压肉，白色指针进入绿区时松开。指针重新开始移动，进绿区按 E 撒盐和胡椒。第一面煎出脆壳后，进绿区点左键翻面，落地后第二面再进绿区按 E 出锅。四步各有 0.7 秒绿区，错过仍可继续。按压中移开准星会取消本次按压，可以重新开始。
3. 到右侧 STACK，依次瞄准金边食材盘，每盘按一次 E，放入底包、肉饼、芝士、生菜和顶包。再对拼装台按 E 把这个汉堡入库。
4. 到绿色 SELL 台按 E 出售库存。精准得分 0 至 4 分分别对应普通 5、良好 6、优质 8、特优 10、完美 12 金币。不同品质一起卖按各自售价求和。
5. Tab 打开商店。20 金币的加宽锅铲开放四格并接管压肉和调味。此后一次取、放、翻、收最多四块，调味分改为第一面脆壳达标分。60 金币的快速装配台让你按 E 提交熟肉后自动拼装。买升级时台上有半成品，先手动完成并入库。自动拼装保留肉饼品质，机器代为翻面或收肉的动作不获得精准加分。

### 肉饼品质

右侧面板显示当前肉饼，多格时瞄准查看。手动调味踩中绿区得 1 分，下列三项各占 1 分。百分比是游戏数值。出锅时锁定品质，拼装按出锅顺序取肉。

- 熟度在 80%～94% 时刚好。两面各煎够 2 秒才可取走，翻面腾空时暂停受热。
- 脆壳的左、右两条分别对应第一面和第二面，两面均达到 85% 得分。压得太轻会影响贴合，煎太久脆壳会焦黑。
- 肉汁至少保留 65% 得分。压得太久会挤出肉汁，错过翻面或出锅时机后流失更快。肉汁耗尽时只卖基础价。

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
|./Burger.ps1 Smoke|独立游戏窗口脚本做出两个完美汉堡和一个过熟汉堡，核对共收入 30 金币，购买加宽锅铲后上料、四连翻，截图在 Saved/Screenshots 下|
|./Burger.ps1 Perf -Tier 4|独立性能图，1–4 静态，5–7 动态，R 重置|
|./Burger.ps1 Bench|从第一档自动跑到第七档后退出。每档 5+30 秒，查 Saved/Logs/Bench1.log 的 BURGER_RESULT|
|./Burger.ps1 Package|预编 Editor，UAT BuildCookRun，Builds/Windows|
|./Burger.ps1 Packed 或 PackedPerf -Tier 7|启动打包厨房或性能图|
|./Burger.ps1 PackedSmoke|打包首轮验证。日志 Saved/Logs/PackedSmoke1.log|
|./Burger.ps1 PackedTest 或 PackedTestPerf|打包 Development 图形模式自动化|

自动化以 Saved/Automation/时间戳/index.json 为准，零通过或存在失败、未运行均返回错误。日志在 Saved/Logs，打包总日志在用户 AppData/Roaming/Unreal Engine/AutomationTool/Logs 对应引擎子目录。请按顺序执行，避免同时链接相同模块。出现 Live Coding 或文件被占用，保存并关闭旧窗口后重新 Init。Maps 复查已有布局和界面，保留手工修改。缺失的界面蓝图可重新生成。图形测量与局限见 [性能](Docs/PERFORMANCE.md) 和 [测试报告](TEST_REPORT.md)。
