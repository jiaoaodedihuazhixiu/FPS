# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.9** + **GameplayAbilitySystem** 的第一人称射击项目，作为学习与作品集项目维护。

## 当前版本：FPS-v0.3.2（2026.12.07）

本版本说明（详细记录见 [Docs/Changelog/FPS-v0.3.2.md](Docs/Changelog/FPS-v0.3.2.md)）：

1. **冲刺能力落地**：`GA_Dash_Base` 从骨架补成可用能力 —— 新增 `IA_Dash` 输入与 `GASCharacter::Input_Dash`；`UCombat::Initiate_Dash` 在**本机**算方向（服务器的 `GetLastMovementInputVector` 恒为零），套一层 `FScopedPredictionWindow` 后用 `TriggerAbilityFromGameplayEvent` 把方向塞进 TargetData 随激活一起上报，两端拿到同一个向量；`ActivateAbility` 从 payload 取方向（缺失时回落加速度 / 朝前），`UAbilityTask_ApplyRootMotionConstantForce` 跑 0.2 秒冲刺、结束时 `ClampVelocity` 保留冲出惯性；`CanActivateAbility` 加体力门槛（不足 30 不激活）与蹲下 / 死亡 / 冲刺中互斥；
2. **cost 与 cooldown 改走 GAS 原生通道**：`GA_Dash_Base` 覆写 5.9 的 `const ApplyCooldown` / `ApplyCost`（旧名 `ApplyCooldownGameplayEffect` 在 5.9 已不存在于基类），由 `CommitAbility` 统一驱动，时长与数值都走 SetByCaller —— 冷却 `Cooldown.Dash`（`DashCooldownDuration`，默认 2 秒，GE 授予同名 tag 供 `CheckCooldown` 拦截），体力 `Data.Cost.Dash`（`DashCostStamina`，默认 -30）；新增 native tag `Event.Movement.Dash` / `Data.Cost.Dash`；
3. **半自动首发射速修正**：`GA_SemiAuto` 的射击间隔改用 `ResolveWeaponData` 局部取值 —— 原来读 `CurrentWeaponData`，而该成员要到 `Super::ActivateAbility` 才赋值，导致首次激活走 0.25 兜底、换枪后第一发沿用上一把枪的射速；
4. **★ GE 的 SetByCaller 键必须填 `DataTag`，`DataName` 不填标签**：5.9 的 `FSetByCallerFloat` 有两个字段 —— `DataTag`（tag 选择器）与已废弃的 `DataName`（FName），引擎求值是「`DataTag` 有效就用 tag，否则回落到 `DataName`」。C++ 侧 `SetSetByCallerMagnitude(FGameplayTag, 值)` 只写 `SetByCallerTagMagnitudes`，所以键一旦填在 `DataName` 里就永远查不到 —— magnitude 按 0 算、属性一点不动，只在 `LogGameplayEffects` 留一条 `magnitude had not yet been set by caller` 的 Error，从表现上极难定位；
5. **新增 / 更新资产**：新增 `BP_GA_Dash`、`GE_DashCost`、`GE_DashCooldown`、`IA_Dash`；`BP_GASCharacter`、`IMC_GASInput`、`DA_Pistol` 同步更新；
6. **下一步**：把 `AbilitySystemComponent` 从 `GASCharacter` 移植到 `PlayerState` —— 让 ASC 的生命周期跟着玩家（而不是跟着身体）走，为死亡 / 重生与换人铺路。

历史版本说明见 [CHANGELOG.md](CHANGELOG.md)（索引）与 [Docs/Changelog/](Docs/Changelog/)（逐版本详情）。

## 分支说明

| 分支 | 实现方式 | 定位 |
| --- | --- | --- |
| `main` | 蓝图主导：武器管理组件、动画蓝图、GAS 能力均在蓝图里搭建 | 日常开发主线 |
| **`cpp-dominant`** | **C++ 主导**：武器的挂载、可见性、Owner 驱动的复制时序全部在 C++ 层实现，蓝图只负责填数据 | 技术参考分支，不合并进 `main` |

`cpp-dominant` 分支存在的意义：把武器系统的"正确做法"用 C++ 固化下来 —— 分层清晰、服务器与客户端行为一致、
全部基于引擎自带的复制与可见性机制，而不是靠蓝图里手连节点去保证。详细说明见
[Docs/Notes/Cpp-Weapon-System.md](Docs/Notes/Cpp-Weapon-System.md)。

## 技术栈

- Unreal Engine 5.9（C++ 与蓝图混合开发）
- GameplayAbilitySystem：`AbilitySystemComponent` / `GameplayAbility` / `GameplayTag` / `GameplayEffect`
- 增强输入（Enhanced Input）
- 动画蓝图 + Property Access（线程安全更新，AnimGraph 在 worker thread 求值）
- Git LFS 管理 `uasset` / `umap` 等二进制资源

## 目录结构

```
Source/FPS/            C++ 源码（Public / Private）
Content/GAS/           角色、武器、能力、输入、动画等资产
Docs/Changelog/        按版本拆分的变更记录
Docs/Notes/            知识点与实现笔记
Config/                项目配置（GameplayTag、输入、渲染等）
```
