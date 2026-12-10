# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.9** + **GameplayAbilitySystem** 的第一人称射击项目，采用 **C++ 主干 + 蓝图表现与数据配置** 的混合架构，作为学习与作品集项目维护。

项目重点不只是完成射击玩法，也包括 GAS 能力生命周期、属性与效果结算、服务器权威、本地预测，以及 Pawn 销毁后玩家状态如何保留等工程实践。

## 项目现状

当前项目已经包含以下主要系统：

1. **第一人称角色与控制**：第一人称相机、手臂与第三人称 Mesh 分离；Enhanced Input 支持移动、视角、跳跃、蹲伏、开火、瞄准与冲刺；
2. **武器与射击**：武器 Actor 管理第一 / 第三人称网格、挂载、弹药与武器数据；GAS 开火框架支持半自动与全自动模式，包含射线检测、服务器伤害结算、射速限制、蒙太奇、枪口与命中表现；
3. **GAS 能力与属性**：瞄准、冲刺、死亡等能力统一使用 `UGA_Base`；`BaseAttributeSet` 包含 Health / Stamina / WalkSpeed / DamageMultiplier 四组属性，GameplayEffect 负责伤害、消耗、冷却和重生属性重置；
4. **玩家状态跨 Pawn 保留**：ASC 与 AttributeSet 归属 `AGASPlayerState`，`OwnerActor` 为 PlayerState、`AvatarActor` 为当前 Character；基础技能、属性与冷却不再跟随旧 Pawn 一起销毁；
5. **死亡与重生**：Health 归零触发 `Ability.Death`，通过死亡 GE 添加 `State.Dead`；角色执行布娃娃、掉枪、输入屏蔽与死亡相机，随后由 GameMode 销毁旧 Pawn、选择 PlayerStart、生成并 Possess 新 Pawn，再通过 Reset GE 恢复属性；
6. **技能生命周期管理**：角色基础技能由 PlayerState 在初始化时授予一次；武器技能由 `UCombat` 在装备时授予，并通过 `FGameplayAbilitySpecHandle` 数组记录，在死亡清理旧武器时移除，避免重生后重复授予 Fire / Aim；
7. **战斗 UI 与动画**：包含准星、弹药计数和属性显示；动画侧包含 Aim Offset、原地转身、FABRIK 持枪 IK 与瞄准 FOV；UI 基础层正在向 Widget / WidgetController 分离的方向整理。

## 当前版本：FPS-v0.3.4（2026.12.10）

本版本在 v0.3.3 的 PlayerState ASC 架构上，完成 **UI 初始化时序修正、死亡 / 重生闭环，以及基础技能与武器技能的生命周期整理**。详细记录见 [Docs/Changelog/FPS-v0.3.4.md](Docs/Changelog/FPS-v0.3.4.md)。

1. **客户端 PlayerState 就绪通知**：`AGASPlayerController` 新增 `OnRep_PlayerState()` 与 `NotifyPlayerStateReady()`；服务器 / 单机在 `BeginPlay`、客户端在 PlayerState 复制完成后触发 `OnPlayerStateReady`，并通过一次性标记避免重复创建 HUD，解决客户端 BeginPlay 时过早读取空 PlayerState 的时序问题；
2. **死亡检测与能力入口**：`UBaseAttributeSet::PostAttributeChange` 在 `Health <= 0` 且尚未死亡时，通过 `Ability.Death` 调用 `TryActivateAbilitiesByTag`；新增 `GA_Death` / `BP_GA_Death` 与 `GE_Death`，由死亡 GE 提供 `State.Dead`，并使用 `State.Dead` 阻止重复进入死亡流程；
3. **死亡表现与服务器清理**：Character 监听 `State.Dead`，仅在 `NewCount > 0` 时进入死亡；服务器移除旧武器技能、销毁武器并启动死亡计时，各端执行输入屏蔽、移动与胶囊碰撞关闭、Mesh 布娃娃、武器物理掉落，以及绑定 `head` 骨骼的死亡相机；
4. **完整重生流程**：死亡计时结束后由 `AGASGameModeBase::RequestRespawn` 接管，依次执行 UnPossess / Destroy 旧 Pawn、移除死亡 GE、随机选择 `APlayerStart`、`RestartPlayerAtPlayerStart` 生成并 Possess 新 Pawn；随后检查 ASC 的 Avatar 是否已切换到新 Character，应用 `GE_ResetAttributeSet` 恢复 Health / Stamina，并恢复角色输入；
5. **基础技能授予修正**：`AGASPlayerState::GrantAbilities` 直接遍历 `StartAbilities`，不再以 `CurrentAbilities` 非空作为前提；Dash、Death 等玩家固有技能仍只在 PlayerState 初始化时由服务器授予一次，重生不移除、不重复授予；
6. **武器技能按 Handle 管理**：`UCombat` 将授予与移除拆为 `GrantWeaponAbilities` / `RemoveWeaponAbilities`；装备武器时创建带 InputID 的 `FGameplayAbilitySpec`，以 `Spec.SourceObject` 记录来源武器，并将 `GiveAbility` 返回的 Handle 保存到 `CurrentWeaponAbilityHandles`；死亡时按 Handle 调用 `ClearAbility`，避免旧 Fire / Aim 残留以及每次重生重复授予；
7. **UI 基础类与命名整理**：`GASUserWidget` 新增 `SetWidgetController` 和蓝图事件 `WidgetControllerSet`，`GASWidgetController` 增加 PlayerController / PlayerState / ASC / AttributeSet 引用；同步修正 `GASUserWisget` → `GASUserWidget`、`GASGamemodeBase` → `GASGameModeBase` 及死亡相机相关属性命名，并在 `DefaultEngine.ini` 中补充 CoreRedirects；
8. **新增 / 更新资产**：新增 `BP_GA_Death`、`GE_Death`、`GE_ResetAttributeSet`；更新 `BP_GASCharacter`、`BP_GASGamemodeBase`、`BP_GASPlayerController`、`BP_GASPlayerState`、`W_PlayerStates`、`DA_Pistol` 与地图出生点配置；
9. **当前边界**：当前重生后血量、耐力与弹药可正常恢复；武器技能 Handle 数组以“同一时间只有一把当前装备武器”为前提。死亡监听解绑、多客户端完整回归，以及更完整的 WidgetController 数据绑定仍需在后续版本中继续完善；
10. **下一步**：完善换弹系统，并增加耐力自动回复 GameplayEffect，处理冲刺消耗后的回复时机与回复速率。

历史版本说明见 [CHANGELOG.md](CHANGELOG.md)（索引）与 [Docs/Changelog/](Docs/Changelog/)（逐版本详情）。

## 分支说明

| 分支 | 实现方式 | 定位 |
| --- | --- | --- |
| `main` | 蓝图主导：武器管理组件、动画蓝图、GAS 能力均在蓝图里搭建 | 日常开发主线 |
| **`cpp-dominant`** | **C++ 主导**：武器的挂载、可见性、Owner 驱动的复制时序全部在 C++ 层实现，蓝图只负责填数据 | 技术参考分支，不合并进 `main` |
| **版本分支（如 `v0.3.4`）** | 对应阶段的完整代码、资产与文档 | 版本开发与回溯 |

`cpp-dominant` 分支存在的意义：把武器系统的实现用 C++ 固化下来——分层清晰、服务器与客户端行为一致，全部基于引擎自带的复制与可见性机制，而不是靠蓝图节点保证。详细说明见 [Docs/Notes/Cpp-Weapon-System.md](Docs/Notes/Cpp-Weapon-System.md)。

## 技术栈

- Unreal Engine 5.9（C++ 与蓝图混合开发）
- GameplayAbilitySystem：`AbilitySystemComponent` / `GameplayAbility` / `GameplayTag` / `GameplayEffect`
- 增强输入（Enhanced Input）
- 动画蓝图 + Property Access（线程安全更新，AnimGraph 在 worker thread 求值）
- 服务器权威、本地预测与属性 / Actor 复制
- Git LFS 管理 `uasset` / `umap` 等二进制资源

## 目录结构

```text
Source/FPS/            C++ 源码（Public / Private）
Content/GAS/           角色、武器、能力、输入、动画、UI 等资产
Docs/Changelog/        按版本拆分的变更记录
Docs/Design/           架构决策与设计文档
Docs/Notes/            知识点与实现笔记
Config/                项目配置（GameplayTag、输入、渲染等）
```
