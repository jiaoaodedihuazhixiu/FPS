# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.9** + **GameplayAbilitySystem** 的第一人称射击项目，采用 **C++ 主干 + 蓝图表现与数据配置** 的混合架构，作为学习与作品集项目维护。

项目重点不只是完成射击玩法，也包括 GAS 能力生命周期、属性与效果结算、服务器权威、本地预测，以及 Pawn 销毁后玩家状态如何保留等工程实践。

## 项目现状

当前项目已经包含以下主要系统：

1. **第一人称角色与控制**：第一人称相机、手臂与第三人称 Mesh 分离；Enhanced Input 支持移动、视角、跳跃、蹲伏、开火、瞄准、换弹、冲刺与切枪；
2. **武器、射击、换弹与切换**：武器 Actor 管理第一 / 第三人称网格、挂载、弹匣 / 备弹与武器数据；GAS 开火框架支持半自动与全自动模式，包含射线检测、服务器伤害结算、射速限制、蒙太奇、枪口与命中表现；GAS 换弹框架包含双端蒙太奇、服务器结算与弹药复制；GAS 切枪框架按复制库存循环切换当前武器，服务器权威执行装备与武器技能移除 / 授予，本地预测端负责即时挂载与第一人称表现，切换后立即刷新弹药与准星 UI；
3. **GAS 能力与属性**：瞄准、冲刺、死亡、切枪、耐力恢复等能力统一使用 `UGA_Base`；`BaseAttributeSet` 包含 Health / Stamina / WalkSpeed / DamageMultiplier 四组属性，GameplayEffect 负责伤害、消耗、冷却、重生属性重置与耐力周期恢复；耐力下降后由服务器权威的 `GA_Recovering_Stamina` 在延迟后施加 `GE_Recovering_Stamina` 自动回复，本地玩家的耐力显示由 `PredictedStaminaComponent` 提前预测；
4. **玩家状态跨 Pawn 保留**：ASC 与 AttributeSet 归属 `AGASPlayerState`，`OwnerActor` 为 PlayerState、`AvatarActor` 为当前 Character；基础技能、属性与冷却不再跟随旧 Pawn 一起销毁；
5. **死亡与重生**：Health 归零触发 `Ability.Death`，通过死亡 GE 添加 `State.Dead`；角色执行布娃娃、掉枪、输入屏蔽与死亡相机，随后由 GameMode 销毁旧 Pawn、选择 PlayerStart、生成并 Possess 新 Pawn，再通过 Reset GE 恢复属性；
6. **技能生命周期管理**：角色基础技能（恢复、切枪、冲刺、死亡）由 PlayerState 初始化时授予一次；武器技能（Fire / Aim / Reload）由 `UCombat` 在装备时授予，并通过 `FGameplayAbilitySpecHandle` 数组记录，在切枪、换枪、死亡清理旧武器时移除；`GA_CycleWeapon` 作为角色常驻能力，不随旧武器的技能 Handle 一起清除，避免切换途中取消自身或重生后重复授予；
7. **战斗 UI 与动画**：包含准星、旧弹药材质计数、独立“弹匣数／备弹数”控件、属性显示与继续整理中的 Widget / WidgetController 分层；耐力条绑定 `PredictedStaminaComponent` 的预测显示值；动画侧包含 Aim Offset、原地转身、FABRIK 持枪 IK、瞄准 FOV 与步枪 / 手枪的装备蒙太奇；
8. **耐力恢复与本地预测显示**：服务器权威的恢复能力按 `DelayDuration` 延迟后施加周期恢复 GE，耐力下降会重置延迟、满值会结束能力；本地玩家通过 `UPredictedStaminaComponent` 提前显示扣减与恢复时间线，预测被拒绝、死亡或 Commit 失败时回到权威值；
9. **弹药拾取（原型）**：`BP_AmmoPickUp` 在角色进入 `Pickup` 碰撞范围时给当前武器调用 `AWeapon::AddReserveAmmo()`，服务器按 `MaxReserveAmmo` 钳制备弹并刷新弹药 UI；当前拾取物为蓝图原型、未开启复制，仅用于单人 / Listen Server 验证。

## 当前版本：FPS-v0.3.7（2026.12.17）

本版本在 v0.3.6 的 GAS 武器切换闭环之上，补齐 **耐力恢复闭环与本地预测显示**：服务器在耐力下降后按延迟自动恢复，客户端通过独立的 `PredictedStaminaComponent` 提前显示扣减与恢复时间线，HUD 耐力条改为读取预测值；同时新增 **弹药拾取物原型**（`AWeapon::AddReserveAmmo` + `BP_AmmoPickUp` + `Pickup` 碰撞配置），并明确“弹药不做客户端预测”的决策，新增元素射击设计基线。详细记录见 [Docs/Changelog/FPS-v0.3.7.md](Docs/Changelog/FPS-v0.3.7.md)。

### 本版本新内容与修正

1. **服务器权威耐力恢复**：`UBaseAttributeSet::PostAttributeChange()` 在服务器端 Stamina 下降时用 `TryActivateAbilitiesByTag()` 触发 `Ability.Recovering.Stamina`；新增 `UGA_Recovering_Stamina`（`InstancedPerActor + ServerOnly + ReplicateNo`），`CanActivateAbility()` 通过 `AGASPlayerState::bCanRecover()` 检查 `MaxStamina > 0 && Stamina < MaxStamina`；激活时绑定 Stamina 变化委托并启动恢复延迟，之后任何耐力下降都会重置延迟，满值或结束时清理计时器、委托和 GE；
2. **恢复 GameplayEffect**：新增 `GE_Recovering_Stamina`（Infinite、Period 0.02s、Stamina `AddBase` +0.5，合计约 25/s；授予 `State.Recovering.Stamina`、`AggregateBySource` 堆叠上限 1）；`UGA_Recovering_Stamina` 用 `ApplyGameplayEffectToOwner()` 施加并保存 `FActiveGameplayEffectHandle`，移除时按句柄精确移除，避免误删其他来源的恢复效果。`DelayDuration`（默认 1s）与 `RecoverEffect` 在蓝图 Class Defaults 中配置；
3. **耐力本地预测显示**：新增 `UPredictedStaminaComponent`，挂在 `AGASPlayerController` 上，仅在本地控制器使用，不复制、不写入 AttributeSet；`NotifyPlayerStateReady()` 中调用 `InitializeFromAbilitySystem()` 绑定 ASC 的 Stamina / MaxStamina / State.Dead，并从已授予的恢复 GA CDO 读取 `DelayDuration`、从 GE CDO 计算每秒恢复量；`GA_Dash_Base::ActivateAbility()` 在 `CommitAbility()` 之前调用 `NotifyPredictedSpend()` 立即扣减显示值，预测被服务器拒绝或 Commit 失败时 `ResyncFromAbilitySystem()` 回到权威值；
4. **HUD 跟随预测值**：`W_PlayerStates` 耐力条不再直接绑定 ASC 的 `Stamina`，改绑 `PredictedStaminaComponent` 的 `OnPredictedStaminaChanged` / `GetPredictedStamina()` / `GetPredictedMaxStamina()`；`AGASPlayerController::NotifyPlayerStateReady()` 在创建 HUD 前先初始化预测组件，避免首帧读到未初始化值；
5. **状态与生命周期保护**：`State.Dead` 变化时预测组件强制回到权威值；本地预测时间线活跃期间忽略权威 Stamina 的变化，避免 RTT 期间服务器继续恢复导致显示值跳高；显示回满后结束本地时间线并重新跟随权威值；`EndAbility()` 清理计时器与属性委托，能力结束即移除恢复 GE；
6. **弹药拾取与备弹修正**：新增 `AWeapon::AddReserveAmmo()`（仅服务器，按 `MaxReserveAmmo` 钳制并复用 `NotifyAmmoChanged()` 刷新）；新增 `BP_AmmoPickUp`、`M_AmmoPickUp`，在 `FPSMap` 中放置拾取物，并通过 `Config/DefaultEngine.ini` 新增 `Pickup` 碰撞配置；`AWeapon::NotifyAmmoChanged()` 增加“只有当前装备武器才能广播”的保护，修复背包内其他武器初始化时把当前武器弹药 UI 覆盖成另一把枪数值的问题；
7. **设计与配置**：新增 `Ability.Recovering.Stamina` / `State.Recovering.Stamina` 标签；`Deferred-Decisions.md` 新增“弹药明确不做客户端预测”的决策与理由；新增 `Docs/Design/Elemental-Shooting-Design.md` 作为后续元素射击系统设计基线；`BP_GA_Recovering_Stamina` 加入 `BP_GASPlayerState` 的 `StartAbilities`；
8. **验证资产与遗留原型**：新增 `BP_GA_Recovering_Stamina_Test` 蓝图验证资产；`BP_GASCharacter` 与 `BP_GASPlayerController` 中仍保留本轮验证用的恢复蓝图原型节点，下一版本需清理或确认关闭。

### 耐力恢复与预测显示流程

#### 1. 服务器权威恢复链

```text
服务器端 Stamina 下降
→ UBaseAttributeSet::PostAttributeChange()（仅 owner authority）
→ ASC->TryActivateAbilitiesByTag(Ability.Recovering.Stamina)
→ UGA_Recovering_Stamina::CanActivateAbility()
   ├─ Super
   └─ AGASPlayerState::bCanRecover()
        MaxStamina > 0 && Stamina < MaxStamina
→ ActivateAbility()
   ├─ 绑定 Stamina 属性变化委托
   └─ StartRecoveryDelay()
        ├─ RemoveEffect()：按句柄移除当前恢复 GE
        └─ SetTimer(DelayDuration)
```

```text
延迟到期 → ApplyEffect()
→ ApplyGameplayEffectToOwner(GE_Recovering_Stamina)
   Infinite / Period 0.02s / Stamina AddBase +0.5（约 25/s）
   GrantedTags: State.Recovering.Stamina
→ Stamina 变化：
   下降 → StartRecoveryDelay()（重置延迟）
   达到 MaxStamina → EndAbility()
→ EndAbility()：清计时器、解绑委托、RemoveEffect()
```

恢复能力为 `ServerOnly`：只在服务器激活、计时和施加 GE，客户端通过属性复制获得权威 Stamina；`State.Recovering.Stamina` 由能力激活标签与恢复 GE 共同授予。

#### 2. 本地预测显示时间线

```text
PlayerState 就绪
→ PlayerController::NotifyPlayerStateReady()
→ PredictedStaminaComponent::InitializeFromAbilitySystem()
   ├─ 绑定 Stamina / MaxStamina / State.Dead
   ├─ 从恢复 GA CDO 读取 DelayDuration
   ├─ 从恢复 GE CDO 计算 RecoveryRatePerSecond（0.5 / 0.02 = 25）
   └─ ResyncFromAbilitySystem()（读取权威初始值并广播）
```

```text
GA_Dash_Base::ActivateAbility()
→ NotifyPredictedSpend(|DashCostStamina|, PredictionKey)
   ├─ 本地显示值立即扣减
   └─ 重新进入恢复延迟
→ CommitAbility()
   ├─ 成功：本地时间线继续，等待服务器确认
   └─ 失败：ResyncFromAbilitySystem()
```

- 本地时间线等待 `RecoveryDelay` 后，按 `RecoveryRatePerSecond` 每帧推进；
- 预测时间线活跃期间忽略权威 Stamina 的变化，避免 RTT 期间服务器仍在恢复导致显示值往上跳；
- 显示回满后结束本地时间线并重新跟随权威值；`State.Dead` 或带 `PredictionKey` 的预测被拒绝时强制 `ResyncFromAbilitySystem()`；
- 预测键只用于失败回滚通知；预测成功时不会用权威值覆盖正在推进的显示时间线。

#### 3. 恢复参数读取

```text
RecoveryDelay ← 已授予恢复 GA 的 CDO（DelayDuration）
RecoveryRatePerSecond ← 恢复 GE CDO 的 Stamina AddBase 修饰器 / Period
```

`TryLoadRecoveryParamsFromAbilitySystem()` 只支持周期性 GE、Stamina `AddBase` 且 CDO 可静态求值的修饰器；无法计算时保留组件上的回退参数（`RecoveryDelay = 2`、`RecoveryRatePerSecond = 10`）并记录警告。

#### 4. 弹药拾取流程（原型）

```text
角色进入 BP_AmmoPickUp 的 Sphere（Pickup 碰撞配置）范围
→ BP_AmmoPickUp 取得重叠角色
→ Combat->GetCurrentWeapon()
→ AWeapon::AddReserveAmmo(Amount)
   ├─ 仅服务器 / Amount > 0 / WeaponData 有效
   ├─ Clamp(CurrentReserveAmmo + Amount, 0, MaxReserveAmmo)
   └─ NotifyAmmoChanged()（只有当前武器会广播 UI）
```

### 当前边界

- 本地预测是“显示时间线”，不是复制的 Stamina 属性；只有 `Dash` 已接入 `NotifyPredictedSpend()`，其他耐力消耗能力需要后续显式调用；
- 恢复能力为服务器权威，客户端不激活能力；恢复 GE 参数解析只支持周期性、Stamina `AddBase`、CDO 可静态求值的修饰器，复杂修饰器会退回组件默认参数；
- `BP_AmmoPickUp` 是蓝图原型：未开启复制，依赖本地重叠事件调用服务器权威的 `AddReserveAmmo()`，目前只适用于单人 / Listen Server 验证；`AmmoAmount` 默认值为 0，`SetAmmoAmount()` 与 `Respawn` 的显示恢复逻辑仍需确认；不支持丢弃 / 拾取整把武器；
- `BP_GASCharacter`、`BP_GASPlayerController` 中仍保留本轮验证用的恢复蓝图原型节点，`BP_GA_Recovering_Stamina_Test` 仍存在；正式链路以 C++ 能力与预测显示组件为准，这些原型应在下一版本清理或确认关闭，避免重复触发；
- 武器图标联动、数字键直选、丢弃 / 拾取整把武器、服务器端无射速校验与武器射线 TargetData 规范化等 v0.3.6 未完成项继续保持；弹药按 `Deferred-Decisions.md §3.1` 明确不做客户端预测；
- 验证状态：本次 C++ 改动已通过 UBT 编译（`FPSEditor Win64 Development`）；双人 PIE 发版前需回归服务器 / 客户端耐力恢复延迟与重置、死亡与满值结束、预测显示与预测拒绝回滚、Dash 后 HUD 表现、弹药拾取只作用于当前武器且不覆盖其他武器 UI。

### 后续路线

1. **下一版本：清理恢复原型并补全拾取闭环**：移除或关闭 `BP_GASCharacter` / `BP_GASPlayerController` 的恢复原型节点与 `BP_GA_Recovering_Stamina_Test`；完善 `BP_AmmoPickUp` 的复制、服务器权威、数值配置与重生显示；实现场景随机生成与拾取枪械（复用 `UnEquipWeapon()` / `EquipWeapon()`，补充备弹并按 `MaxReserveAmmo` 钳制）；
2. **规范化武器射线 TargetData**：当前传起点与方向的补丁方式仍会使首发偏移，下一版本规范化为 `WaitTargetData` / 视点同步方案；
3. **之后**：按 `Docs/Design/Elemental-Shooting-Design.md` 进入元素系统实现（`Element.Type.*`、`UElementComponent`、元素附着与两两反应、`GA_SpawnBlock` 障碍物），保持服务器权威与双端表现一致。

历史版本说明见 [CHANGELOG.md](CHANGELOG.md)（索引）与 [Docs/Changelog/](Docs/Changelog/)（逐版本详情）。

## 分支说明

| 分支 | 实现方式 | 定位 |
| --- | --- | --- |
| `main` | 蓝图主导：武器管理组件、动画蓝图、GAS 能力均在蓝图里搭建 | 日常开发主线 |
| **`cpp-dominant`** | **C++ 主导**：武器的挂载、可见性、Owner 驱动的复制时序全部在 C++ 层实现，蓝图只负责填数据 | 技术参考分支，不合并进 `main` |
| **版本分支（如 `v0.3.7`）** | 对应阶段的完整代码、资产与文档 | 版本开发与回溯 |

`cpp-dominant` 分支存在的意义：把武器系统的实现用 C++ 固化下来——分层清晰、服务器与客户端行为一致，全部基于引擎自带的复制与可见性机制，而不是靠蓝图节点保证。详细说明见 [Docs/Notes/Cpp-Weapon-System.md](Docs/Notes/Cpp-Weapon-System.md)。

## 技术栈

- Unreal Engine 5.9（C++ 与蓝图混合开发）
- GameplayAbilitySystem：`AbilitySystemComponent` / `GameplayAbility` / `GameplayTag` / `GameplayEffect`
- 增强输入（Enhanced Input）
- 动画蓝图 + Property Access（线程安全更新，AnimGraph 在 worker thread 求值）
- 服务器权威、本地预测与属性 / Actor 复制
- 本地预测显示（`PredictedStaminaComponent`：本地显示时间线、预测键拒绝回滚）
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
