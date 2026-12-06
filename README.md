# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.8** + **GameplayAbilitySystem** 的第一人称射击项目，作为学习与作品集项目维护。

## 当前版本：FPS-v0.3.1（2026.12.06）

本版本说明（详细记录见 [Docs/Changelog/FPS-v0.3.1.md](Docs/Changelog/FPS-v0.3.1.md)）：

1. **属性集重构**：`FPSAttributeSet` 更名为 `BaseAttributeSet`，从「血量 + 移速」两组扩为四组八属性 —— Health / Stamina / WalkSpeed / DamageMultiplier（各带 Max 上限，对应元素弹药设计：水弹回血、冲刺耗耐力、雷弹加速、火弹叠伤害倍率）；补齐 `PreAttributeChange` 统一钳制与 `PostGameplayEffectExecute` 回写，全部属性 `REPNOTIFY_Always` 复制；`GASCharacter` 以默认子对象挂载属性集，旧资产经 `DefaultEngine.ini` 的 `ClassRedirects` 无缝迁移；
2. **伤害结算链路打通**：`GA_Fire_Base::FireOnce` 在权威端命中后调用 `ApplyDamageEffect` —— 由 `WeaponData.DamagePerAmmo`（新增字段，默认 10）经 SetByCaller 写入 `Data.Damage`，TargetData 直接由 `FHitResult` 构造，配套新资产 `GE_AmmoDamage`；目标没有 ASC 时 GE 静默失败并打日志；
3. **半自动射速冷却**：`GA_SemiAuto` 覆写 `ActivateAbility` / `CanActivateAbility` / `GetCooldownGameplayEffect`，激活时以 `1 / FireRatePerSecond` 为 SetByCaller 时长施加 `GE_SemiAutoCooldown`，改走 GAS 原生 `CheckCooldown` 拦截连点；新增 native tag `Cooldown.Weapon.SemiAuto`；
4. **资产重组与 UI**：开火 GA 蓝图（`BP_GA_SemiAuto` / `BP_GA_FullAuto`）迁入 `Content/GAS/Gameplay/Ability/Fire`，GE 统一归入 `Gameplay/Effect`；HUD 血条 `W_Healthbar` 升级为玩家状态面板 `Content/GAS/UI/Widget/W_PlayerStates`，`WBP_Overlay`、`BP_GASCharacter`、`GC_Fire_ThirdPerson`、`DA_Pistol` / `DA_Rifle` 同步更新；
5. **代码清理**：`Retical` → `Reticle` 拼写修正（材质变量、动态实例、Getter 三处，配 `PropertyRedirects` 保资产引用）；`WeaponData` 属性分类整理（`Abilities` / `GripPoints` / `Combat|Damage`）；
6. **下一步**：补完冲刺（接 Stamina 消耗）与角色的死亡 / 重生流程。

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

- Unreal Engine 5.8（C++ 与蓝图混合开发）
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
