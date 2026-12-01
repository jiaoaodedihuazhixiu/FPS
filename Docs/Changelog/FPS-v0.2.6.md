# FPS-v0.2.6

> 全自动开火落地：开火能力拆成三层（`GA_Fire_Base` / `GA_SemiAuto` / `GA_FullAuto`），全自动用定时器循环 `FireOnce`，FP 蒙太奇按射速同步每发重启；能力授予管线正式接通（`StartAbilities` + `WeaponData.AbilitiesToGrant`，InputID 由 C++ 构造函数设定），替换掉 demo 临时授予。下一步进入 v0.3.0：先解决 FP / TP 弹道不匹配（与准星设置一起做），再攻能力与属性。

## 本版本范围

- 开火能力三层结构：`GA_Fire_Base` 提供公共链路（激活 / 松手结束 / 双端射线 / 表现层钩子），`GA_SemiAuto` 与 `GA_FullAuto` 两个子类分别承载半自动与全自动差异；
- 全自动开火：`GA_FullAuto` 重写 `StartFire`——首发立即 `FireOnce`，之后 `FTimerHandle` 按 `1 / FireRatePerSecond` 循环；`StopFire` 清定时器；`OnFireTimer` 带 `IsActive` 自清兜底；
- FP 开火蒙太奇分模式处理：半自动固定速率 1.0 逐发播放、结束带 0.1s 混出；全自动 `PlayRate = 段长 / 射速间隔`、每发重启对齐射速、结束零混出（全自动不需要混出，混出太长会导致动画叠加拖沓）；
- 能力授予管线：`GASCharacter` 新增 `StartAbilities` / `GetAbilities()` / `GrantAbilities()`，能力来源 = 角色基础能力 + 当前武器 `WeaponData.AbilitiesToGrant`；InputID 改为各 GA 的 C++ 构造函数自设（CDO 读取），删除 `PossessedBy` 里的 demo 硬编码授予；
- TP 开火蒙太奇恢复走 `GC_Fire_ThirdPerson`（每发 cue 触发，将就用；将来迁 `ABP_ThirdPerson` 状态机）。

## 源码

- `AbilitySystem/GameplayAbilities/Fire/`（新增子目录）：`GA_Fire_Base` 迁入；新增 `GA_FullAuto.h/.cpp`、`GA_SemiAuto.h/.cpp`；
- `GA_Fire_Base.h/.cpp`：构造函数设 `InputID = EFPSInputID::Fire`；新增 `PlayFirstPersonMontage` / `EndFirstPersonMontage` 虚函数钩子与 `bIsLocallyControlled` 缓存（基类只设标志，子类实现播放差异）；`FireOnce` 每发调播放钩子；`EndAbility` 在 `Super` 之前调停止钩子；
- `GA_FullAuto.h/.cpp`（新增）：`FireTimerHandle` 定时器循环 `FireOnce`；FP 蒙太奇射速同步（`PlayRate = Section长度 / FireInterval`）、`Montage_Stop(0.0f)`；
- `GA_SemiAuto.h/.cpp`（新增）：FP 蒙太奇速率 1.0、`Montage_Stop(0.1f)`；
- `GA_Base.h`：新增 `InputID`（`EFPSInputID`，CDO 可读取，蓝图可覆盖）；`EFPSInputID` 扩展 `Dash = 5`；
- `GA_Aim_Base.cpp`：构造函数设 `InputID = Aim`；
- `GASCharacter.h/.cpp`：新增 `StartAbilities`（EditAnywhere 基础能力）、`CurrentAbilities` 运行时缓存、`GetAbilities()`（收集 + 去重）、`GrantAbilities()`（从 CDO 读 InputID 后 `GiveAbility`）、`GetCurrentAbilities` / `GetStartAbilities` 蓝图可读接口；`PossessedBy` 顺序为 `InitAbilityActorInfo` → `SpawnInventoryWeapons` → `GetAbilities` → `GrantAbilities`，demo 授予删除；
- `WeaponData.h`：`AbilitiesToGrant` 元素类型由 `UGameplayAbility` 收窄为 `UGA_Base`；
- `Config/DefaultEngine.ini`：补重定向（类迁移至 Fire/ 子目录等）。

## 资产

- `FP_AM_PistolFire` / `FP_AM_Rifle_Fire`：蒙太奇调整（配合全自动速率同步，本次改动已保存——上次"蒙太奇不播放"部分源于资产改动未保存）；
- `DA_Pistol` / `DA_Rifle`：配置 `AbilitiesToGrant`（手枪 → Semi，步枪 → FullAuto），补 FP 待机 / 瞄准 / 冲刺动画引用；
- `BP_GASCharacter`：配置 `StartAbilities`。

## 本版本边界

- **目前的问题总结（只记录，不修复）**：
  1. `AM_MM_Rifle_Fire` 蒙太奇之前缺 `DefaultSlot` 导致 TP 蒙太奇不播——临时方案是在原有轨道上又加了一条 `DefaultSlot` 轨道，非正规修法；
  2. 第一人称与第三人称弹道不匹配（射线起点不同）；
  3. 原地转身 bug（v0.2.4 起记录，不修复，此后不再提及）；
  4. 第三人称下枪械 FABRIK 插槽处的左手会在开火时前后抽搐——与原地转身一样只记录、不修复；
- 开火仍无弹药消耗（cost）与冷却（cooldown）；
- TP 开火蒙太奇为逐发 cue 触发的临时方案，将来迁 `ABP_ThirdPerson` 状态机；
- **下一步（v0.3.0）**：先解决 FP / TP 弹道不匹配——该问题的修复刚好与设置准星撞在一起，两者一起做；之后重点转向能力与属性（伤害链路 `Data.Damage` → `Health`、弹药 / 换弹）。
