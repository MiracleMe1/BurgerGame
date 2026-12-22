# 工程边界

- BurgerRules.h 的 FTuning 和 BurgerRules.cpp 的 Catalog 是默认规则来源。FGrill 固定 8 列寻址，按边长启用格子。UseGrill 根据准星所在格下肉或收肉。机器通过 Load 补满。上料递增 Serial。飞行只由当前格子的年龄推进，落地不依赖动画回调。Select 的参数是从局部台面换算的连续网格坐标和目标状态。窗口夹到边缘，按距离与 ID 稳定排序，手动和机器共用冷却。
- FSlot 按面累积 Contact、Pressed 和 Brown，Cook、JuiceLoss 记录整块肉饼的累计变化。FGrill::Advance 每个子步使用当前 Power 的倍率，腾空后只对落地剩余时间积分。Tried 用四个位记录已判定的翻面节点，失败也消耗机会。随机流按局初始化，图形回归使用固定种子。
- 06_ColdRoom 沿用 Supply 工位引用，原点在门槛。ABurgerRoom::BuildColdRoom 给库墙和滑门创建碰撞，门扇各自带 ColdDoor 交互。货架由隐藏的 Counter 负责碰撞。ABurgerPilot::Use 需要射线命中货架并通过 InsideColdRoom 检查才会调用 TakeRaw。玩家离开后门自动关闭，门槛处保持通行。
- Tools/BuildColdRoom.py 从 Blender 导出冷库和独立门扇。Tools/ExportAssemblyLayers.py 从 SM_Assembly.blend 提取五层食材。Tools/InstallStations.py 将冷库和 SM_Assembly_128 挂到原工位，设置 Kitchen_Scenery 的 AssemblyIngredients。初始化只在新建厨房时运行此步骤，避免覆盖手调的工位位置。
- STACK 前沿五个食材盘各有独立的 Visibility 查询盒。AddLayer 检查顺序，放肉时扣一块熟肉。Layers 为 2 至 5 时，半成品占用一块熟肉，Pack 完成手动装配并端起，自动装配产出留在 Stock。PickUp 将库存和加价转到 Carried 与 CarriedBonus，Sell 只结算托盘。快速装配台或自动出餐机解锁 Submit，台上已有的半成品仍须手动端起，避免和自动队列重叠。
- 每个 ABurgerMode 拥有一份 FRun。Step 将游戏 Delta 切成至多 50 ms 的子步，依次烹饪、装配、机器调度和 30 秒滑窗。FLedger 核对收集、制作和金币守恒。只在 Sell 后检查胜利。自动化每 0.5 秒检查一次，积压 96 时停补，8 个、8 秒或达到目标即售。整批投料可能跨过停补阈值。换图重建对象，无静态单局数据。
- ABurgerPilot 一次注册本地 Enhanced Input，持有映射和 UBurgerHUD，EndPlay 移除。ABurgerCook 使用胶囊、移动组件和相机。ABurgerRoom::Trace 通过 Visibility 首个阻挡组件分派 EStation，工具、装饰和食材均不挡射线。抽象使用工位枚举和公共接口函数。L_Kitchen 持久化一个 ABurgerRoom、六个 ABurgerFixture、房间、灯具和标牌。Build 校验引用和工位类型。运行时烤架、装配、库存实例挂到工位根组件，射线交点换算到工位局部坐标。多出生点时报错保留手工对象。
- 五个 Widget Blueprint 存储布局。UBurgerHUD::BindScreens 根据控件名绑定委托，ABurgerPilot 保存和加载灵敏度，P 和 Esc 映射到同一暂停动作。规则委托触发数量提示与单声道程序音调，间隔限频。中文沿用 UE DroidSansFallback。状态每约 120 ms 刷新，准星逐帧跟随。商店继续模拟，暂停和结算冻结。菜单的重开通过 OpenLevel 实现。
- 肉饼状态变化时重建最多 64 格到各色 ISM 的索引。飞行时只改活跃变换，集中标脏。装配复用五个单实例组，无动画回调。库存按序号增量添加，全部售出一次清空，厨房最多可见 588 个。压力场景使用独立数组、相同姿态和库存生成函数。该图不步进生产规则。
- Tools/Maps.py 调用仅在 Editor 编译的 BurgerKitchenEditor 和 BurgerLayoutsEditor 创建缺失资产，已有厨房和控件树优先。Tools/KitchenView.py 只定位视口。静态场景使用共享材质实例，动态几何与材质来自 Engine/BasicShapes，文字为引擎字体，舷窗、鱼群、音调和交互为本项目程序生成。开发测试由 WITH_DEV_AUTOMATION_TESTS 保护。
