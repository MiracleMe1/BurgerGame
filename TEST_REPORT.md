# 验证记录

## 累计翻压、火力、冲刺与出餐 · 2026-12-23

- 编辑器自动化报告 `Saved/Automation/20261223-040632/index.json` 通过 13/13。覆盖双面接触计时、腾空冻结、每个节点只判定一次、四次暴击叠加、五档火力倍率、中途转火、出餐结算和冲刺冷却。FullRun 模拟售出 500 份。
- `Smoke1.log` 中三块肉饼分别手动翻面三次，暴击次数 0、2、0，品质分 4、6、1。实际交付 3 份合计 34 金币，购买 20 金币加宽锅铲后完成四连翻。
- 通过未打包的编辑器游戏检查了冷库进出、旋钮、按压、翻面、拼装和端餐画面。截图在 [Docs/Screenshots](Docs/Screenshots)。本轮未打包。
- 另在独立 UE 编辑器进程中启动和结束 PIE。`TestKitchenPIE.log` 记录了 L_Kitchen、BurgerCook_0 和 KITCHEN_PIE_OK。启动复核检查了六个工位与五层食材引用。

## 步入式冷库和装配台 · 2026-12-23

- `Saved/Automation/20261223-034311/index.json` 通过 12/12。验证滑门打开、门槛保护、离开关闭及五个料盘的独立模型。
- `Smoke` 从冷库门外瞄准货架取肉失败，进库后取肉成功。完成三份汉堡和四格升级，最终售出 3 份，共 30 金币。装配台五层模型及配色已用截图核对。

## 熟度、双面脆壳和肉汁 · 2026-12-23

- 编辑器自动化报告 `Saved/Automation/20261223-030108/index.json` 通过 12/12。`PattyMeters` 覆盖翻面暂停受热、独立结壳、轻压、过压、煎焦降价和出锅后的品质保存。
- `Saved/Logs/Smoke1.log` 中 `BURGER_PRICES` 确认两个完美汉堡各 12 金币、一个过熟汉堡 6 金币，共 30 金币。`BURGER_OK` 确认售出 3 个、花费 20 金币升级并完成四连翻。对照截图为 `Saved/Screenshots/WindowsEditor/BurgerCrust.png` 和 `BurgerOverdone.png`。
- 通过 MCP 在 L_Kitchen 编辑器视口启动和结束试玩。未打包。

## 薄压肉饼四步操作 · 2026-12-22

- 原项目 `Test` 通过 11/11，报告在 `Saved/Automation/20261222-231014/index.json`。测试包含取消按压、重复撒料、四次精准判定、五档品质合售 41 金币、中途升级和全流程模拟。
- `Smoke` 通过。连续两次单格下肉、按压、撒料、翻面和出锅，拼装出售后共 24 金币，购买加宽锅铲并完成四连翻。压肉、撒料和焦壳画面在 `Saved/Screenshots/WindowsEditor`。未打包。

## 单格烤架和肉饼品质 · 2026-12-22

- 在原项目编译 Editor，`Test` 通过 10/10，报告在 `Saved/Automation/20261222-224018/index.json`。Quality 覆盖两次时机、0.7 秒边界、混合售价、装配台保留品质和升级解锁四格。FullRun 模拟售出 500 个。
- 在 UE 编辑器选中视口 PIE 确认开局一格和三档价格。另用 `Smoke` 图形脚本验证连续完成两个完美汉堡，累计 24 金币，购买 20 金币加宽锅铲后成功四连翻。未重新打包。加分窗口的实际手感待玩家试玩。

## 手动煎肉和拼装 · 2026-12-22

- 运行中的编辑器占用原项目 DLL。在 `Saved/ManualBuild` 用相同源码和项目内容编译，`Test` 通过 9/9，报告为该副本下的 `Saved/Automation/20261222-222319/index.json`。覆盖手动取放、逐块收肉、逐层拼装、错误顺序、等待、重复入库、升级中保留半成品及模拟通关。
- 首次图形检查发现斜视角下近排肉饼遮住后排空格的选取。修正后 `Smoke` 与 `PackedSmoke` 都按准星逐个做完 4 个汉堡，售得 20 金币，购买加宽锅铲后再次上料并四连翻。两个日志均有 `BURGER_OK`。试玩版在 `Builds/Manual/Windows/BurgerGame.exe`。真人操作手感和整局节奏仍待试玩。

## 早期版本

本机 UE 5.8.3 CL58210709，VS 2022 / 18，MSVC 14.44 / 14.52，SDK 10.0.26100.0。原工程为空白 C++ 模板，无自有地图。
M0 首次 ./Burger.ps1 Editor 编译通过，链接退出 6，UnrealEditor.exe 占用 DLL。Maps 在模板模块上生成两图，脚本标记检查参数错误已修。
旧 DLL 就地备份为 .bak 后 ./Burger.ps1 Init 返回 0，Maps.log 两张图各 1 个出生点。首轮和二轮均为 1 个 Actor。Build.version 标 5.8.3，运行时日志标 5.8.4，同 CL58210709。
M1 ./Burger.ps1 Test 通过 1/1，20261220-223459。NullRHI 加载厨房 BurgerMode。待验证鼠标、长按及视角。
M2 ./Burger.ps1 Test 通过 2/2，20261220-223841。首轮 4→20、重复提交和空卖测试通过。UMG 与五层库存待图形检查。
M3 ./Burger.ps1 Test 通过 4/4，20261220-224221。修正 UE 格式字符串检查，升级与选区通过。
M4 ./Burger.ps1 Smoke 完成，截图见 Saved/Screenshots。./Burger.ps1 TestPerf 20261220-224854 通过 8/8，含 7 档切换及清空。首次 FullRun 在 224741 首笔过早取料导致 7/8，修正测试决策后复测通过，图形采样另记。

## M5 与编辑器可视化复测 · 2026-12-21

- 原地图只含出生点。首次写入厨房时旧编辑器占用文件，关闭后运行两次 `./Burger.ps1 Maps`，每次均得到 20 个厨房对象、6 个工位、4 盏灯和 5 个界面蓝图。两图各一个出生点。第二轮没有重写厨房。详见 Saved/Logs/Maps.log。
- `./Burger.ps1 Edit` 在 UE 编辑器打开 L_Kitchen，视口能看到厨房和右侧大纲。地图检查零错误、零警告。Saved/Logs/BurgerGame.log 含 BURGER_KITCHEN_VIEW。编辑器的播放模式为独立进程游戏。按 P、点击设置，确认显示已保存的 201%，点击返回、退出，编辑器保留。未修改个人灵敏度。
- `./Burger.ps1 Package` 编译 Editor 和 Win64 Development，UAT BuildCookRun 成功，退出码 0。程序在 Builds/Windows/BurgerGame.exe。UI 目录显式加入 Cook，材质实例由关卡引用。
- 下表各命令以 `./Burger.ps1` 开头。结果在 Saved/Automation/对应编号/index.json。覆盖玩法规则、界面、滑块和配置回读、Y 轴翻转、P 和 Esc 共用动作、烤架位姿变化或性能档位切换。

|命令|地图|通过|报告编号|
|---|---|---|---|
|Test|厨房，Editor -game 无渲染|9/9|20261221-182411|
|TestPerf|性能，Editor -game 无渲染|9/9|20261221-182434|
|PackedTest|厨房，打包图形模式|9/9|20261221-182630|
|PackedTestPerf|性能，打包图形模式|9/9|20261221-182643|

`Smoke` 和 `PackedSmoke` 均走通首批烹饪、装配、出售 4 个、花费 20 金币升级和再次四连翻。日志为 Saved/Logs/Smoke1.log、PackedSmoke1.log。前者在加入 P 前运行，后者已包含 20 个按键映射，加载 WBP_HUD。画面保存在 Saved/Screenshots/WindowsEditor 和 Builds/Windows/BurgerGame/Saved/Screenshots/Windows。脚本按初始工位坐标行走和瞄准，调整布局后需要同步更新脚本。

**节奏模拟**　PackedTest 的 FullRun 从零开始，首次销售和升级均在 17.80 秒，64 格在 137.30 秒，全自动在 377.30 秒，卖出 500 个在 643.25 秒（10 分 43.25 秒）。这是规则模拟时间。真人完整通关时间、重复重开、嵌入式 PIE、干净工作副本复现仍未验证。性能数据和适用范围见 [性能记录](Docs/PERFORMANCE.md)。
