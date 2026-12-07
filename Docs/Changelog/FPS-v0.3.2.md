# FPS-v0.3.2（2026.12.07）

> **本版本范围**：冲刺能力落地（输入 → payload 传向 → RootMotion 位移 → 体力 / 冷却）+ cost / cooldown 改走 5.9 原生 GE 通道 + 半自动首发射速修正。元素弹药、死亡 / 重生流程不在本版本。

## 源码

- **冲刺能力**（`GA_Dash_Base.h/.cpp`）：从注释掉的骨架补成可用能力 —— `CanActivateAbility` 加体力门槛（`GetStamina() < |DashCostStamina|` 不激活）与「蹲下 / 已死亡 / 冲刺中」互斥；`ActivateAbility` 调 `CommitAbility` 后，从 `TriggerEventData->TargetData` 的 `SourceLocation` 取冲刺方向（缺失时回落 `GetCurrentAcceleration` → 角色前方 → 直接结束），再用 `UAbilityTask_ApplyRootMotionConstantForce` 施加 `DashStrength` / `DashDuration`（默认 2000 / 0.2s），结束走 `ERootMotionFinishVelocityMode::ClampVelocity` 把速度钳到 `MaxWalkSpeed` 保留冲出惯性，`OnDashFinished` 回调里结束能力。
- **cost / cooldown 走原生通道**：覆写 5.9 的 `const ApplyCooldown` / `ApplyCost`（5.9 已把旧名 `ApplyCooldownGameplayEffect` / `ApplyCostGameplayEffect` 从基类移除，只剩 `ApplyCooldown` / `ApplyCost`，由 `CommitAbility` → `CommitExecute` 调用），并用 `GetCooldownGameplayEffect` / `GetCostGameplayEffect` 指向 `DashCooldown` / `DashCost`；两者都自建 spec 写 SetByCaller —— 冷却写 `Cooldown.Dash`（`DashCooldownDuration`，默认 2 秒，GE 授予同名 tag 供 `CheckCooldown` 拦截），体力写 `Data.Cost.Dash`（`DashCostStamina`，默认 -30）。
- **输入链路**（`Combat.cpp`、`GASCharacter.h/.cpp`）：新增 `UCombat::Initiate_Dash` + `GASCharacter::Input_Dash` + `IA_Dash` 绑定。方向必须在**本机**算（服务器的 `GetLastMovementInputVector` 恒为零），因此把方向塞进 `FGameplayAbilityTargetData_LocationInfo` 的 `SourceLocation`，套一层 `FScopedPredictionWindow` 后走 `TriggerAbilityFromGameplayEvent`，让 payload 随 `ServerTryActivateAbilityWithEventData` 一起到达服务器，两端读到同一个向量。
- **半自动首发射速修正**（`GA_SemiAuto.cpp/.h`）：射击间隔改为 `CurrentWeaponData ? CurrentWeaponData : ResolveWeaponData(ActorInfo)` 局部取值 —— 原来只读 `CurrentWeaponData`，而该成员要到 `Super::ActivateAbility` 才赋值，导致首次激活走 0.25 兜底、换枪后第一发沿用上一把枪的射速；`CanActivateAbility` 补 `const` 并移到 `public`。
- **native tag**（`FPSTags.h/.cpp`）：新增 `Event.Movement.Dash`、`Data.Cost.Dash`；`Combat` 内若干 `if (ASC)` 收紧为 `IsValid(ASC)`。

## 资产

- 新增：`Content/GAS/Gameplay/Ability/BP_GA_Dash`、`Content/GAS/Gameplay/Effect/Dash/GE_DashCost` / `GE_DashCooldown`、`Content/GAS/Input/InputActions/IA_Dash`。
- 更新：`BP_GASCharacter`（挂 `IA_Dash`）、`IMC_GASInput`（加 Dash 映射）、`DA_Pistol`、`FPSMap`。

## 本版本边界

- **★ GE 的 SetByCaller 键必须填 `DataTag`，`DataName` 不填标签**：5.9 的 `FSetByCallerFloat` 同时带 `DataTag`（tag 选择器）与已废弃的 `DataName`（FName），`AttemptCalculateMagnitude` 的逻辑是「`DataTag` 有效就用 tag，否则回落到 `DataName`」；而 C++ 侧 `SetSetByCallerMagnitude(FGameplayTag, 值)` 只写 `SetByCallerTagMagnitudes`。键一旦填在 `DataName` 里就永远查不到 —— magnitude 按 0 算、属性一动不动，只在 `LogGameplayEffects` 留一条 `magnitude had not yet been set by caller` 的 Error，从表现上极难定位。正确做法是在 GE 的 modifier 里把键填在 tag 那一栏。
- **Instant 型 GE 不能用 `ApplyGameplayEffectSpecToOwner` 的返回值判断成败**：引擎给即时效果返回 `FActiveGameplayEffectHandle::GetInstantExecutedHandle()`，`IsValid()` 恒为 false；只有 `HasDuration` 的 GE 才返回真实句柄。因此「冷却好使」证明不了「cost 也好使」——两者在 `HasNetworkAuthorityToApplyGameplayEffect` 之后就走不同分支了。
- **5.9 重排了 `EGameplayModOp`**：`AddBase=0`、`MultiplyAdditive=1`、`DivideAdditive=2`、`Override=3`、`MultiplyCompound=4`、`AddFinal=5`，`Additive` / `Multiplicitive` / `Division` 只作为 0 / 1 / 2 的兼容别名保留。
- 服务器侧的射速与冲刺合法性校验仍未做（登记在 `Docs/Design/Deferred-Decisions.md`）；冲刺目前只有体力门槛，没有「冲刺中不可再次触发」之外的状态机。
- **下一步**：把 `AbilitySystemComponent` 从 `GASCharacter` 移植到 `PlayerState` —— 让 ASC 生命周期跟着玩家而不是跟着身体，为死亡 / 重生与换人铺路。
