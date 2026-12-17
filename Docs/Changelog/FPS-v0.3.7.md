# FPS-v0.3.7（2026.12.17）

> **本版本范围**：在 v0.3.6 的 GAS 武器切换闭环之上，完成耐力消耗 → 延迟 → 自动恢复闭环（服务器权威 `GA_Recovering_Stamina` + 周期 `GE_Recovering_Stamina`），新增本地玩家耐力预测显示（`UPredictedStaminaComponent` + HUD 绑定），并加入弹药拾取物原型（`AWeapon::AddReserveAmmo` + `BP_AmmoPickUp` + `Pickup` 碰撞配置）。同时记录“弹药明确不做客户端预测”的决策，新增元素射击设计基线。

## 源码

- **耐力下降触发恢复**：`UBaseAttributeSet::PostAttributeChange()` 在 owner 权威端检测到 `Stamina` 下降时调用 `ASC->TryActivateAbilitiesByTag(Ability.Recovering.Stamina)`；健康死亡触发分支整理为在 ASC 判空之后统一处理。
- **恢复能力**：新增并实现 `UGA_Recovering_Stamina`（`InstancedPerActor + ServerOnly + ReplicateNo`），资产标签 `Ability.Recovering.Stamina`，`ActivationOwnedTags` 添加 `State.Recovering.Stamina`；`CanActivateAbility()` 通过 `AGASPlayerState::GetAttributeSet()` 与 `bCanRecover()` 检查 `MaxStamina > 0 && Stamina < MaxStamina`；激活时绑定 `Stamina` 属性变化委托并启动恢复延迟，任何耐力下降都会重置延迟，达到 `MaxStamina` 时结束能力；`EndAbility()` 清理计时器、解绑委托并按 `FActiveGameplayEffectHandle` 移除本能力施加的恢复 GE。
- **恢复 GameplayEffect**：新增 `GE_Recovering_Stamina`（Infinite、Period 0.02s、Stamina `AddBase` +0.5，合计约 25/s；授予 `State.Recovering.Stamina`、`AggregateBySource` 堆叠上限 1）；`UGA_Recovering_Stamina::ApplyEffect()` 用 `ApplyGameplayEffectToOwner()` 施加并缓存句柄，`RemoveEffect()` 只移除该句柄，避免按 GrantedTag 误删其他恢复效果。
- **恢复参数**：`UGA_Recovering_Stamina` 新增 `RecoverEffect` 与 `DelayDuration`（默认 1s）配置；`AGASPlayerState` 新增 `bCanRecover()`。
- **本地耐力预测显示**：新增 `UPredictedStaminaComponent`（挂在 `AGASPlayerController` 上），仅本地控制器初始化，不复制、不修改 AttributeSet；绑定 ASC 的 `Stamina` / `MaxStamina` / `State.Dead`；`NotifyPredictedSpend()` 立即扣减显示值并重新进入恢复延迟，支持带 `FPredictionKey` 的版本在预测被拒绝时通过 `ResyncFromAbilitySystem()` 回滚；`TickComponent()` 按 `RecoveryDelay` 与 `RecoveryRatePerSecond` 推进本地恢复时间线，满值、死亡或 Commit 失败时回到权威值；恢复参数从已授予恢复 GA 的 CDO 与恢复 GE 的 CDO 读取（Stamina `AddBase` 量 / Period）。
- **冲刺接入**：`UGA_Dash_Base::ActivateAbility()` 在 `CommitAbility()` 之前调用 `NotifyPredictedSpend(FMath::Abs(DashCostStamina), ActivationInfo.GetActivationPredictionKey())`，`CommitAbility()` 失败时 `ResyncFromAbilitySystem()`；扣减量仍由 GAS Cost 结算，显示层只提前展示。
- **PlayerController 初始化时序**：`NotifyPlayerStateReady()` 在触发 `OnPlayerStateReady()`（HUD 创建）之前调用 `PredictedStaminaComponent->InitializeFromAbilitySystem()`。
- **弹药与拾取**：新增 `AWeapon::AddReserveAmmo(int32 Amount)`（仅服务器、`Amount > 0`、按 `MaxReserveAmmo` 钳制并调用 `NotifyAmmoChanged()`）；`AWeapon::NotifyAmmoChanged()` 增加“只有当前装备武器才广播弹药 UI”的保护；`UCombat::GetCurrentWeapon()` 标记为 `BlueprintCallable`。
- **标签与配置**：新增 native tag `Ability.Recovering.Stamina` / `State.Recovering.Stamina`，同步写入 `DefaultGameplayTags.ini`；`DefaultEngine.ini` 新增 `Pickup` 碰撞配置。
- **文档**：`Docs/Design/Deferred-Decisions.md` 新增 §3.1“弹药明确不做客户端预测”；新增 `Docs/Design/Elemental-Shooting-Design.md`（元素射击设计基线）。

## 耐力恢复与预测显示流程

1. 服务器端 Stamina 下降 → `UBaseAttributeSet::PostAttributeChange()` → `TryActivateAbilitiesByTag(Ability.Recovering.Stamina)`。
2. `CanActivateAbility()`：父类检查通过，且 `AGASPlayerState::bCanRecover()` 为真（`MaxStamina > 0 && Stamina < MaxStamina`）。
3. `ActivateAbility()`：绑定 Stamina 变化委托，调用 `StartRecoveryDelay()`：先移除当前恢复 GE，再按 `DelayDuration` 重新计时。
4. 延迟到期 → `ApplyEffect()` → `ApplyGameplayEffectToOwner(GE_Recovering_Stamina)`；周期 GE 每 0.02s 增加 0.5 Stamina（约 25/s），并授予 `State.Recovering.Stamina`。
5. `HandleStaminaChanged()`：Stamina 再次下降 → 重置恢复延迟；`Stamina >= MaxStamina` → `EndAbility()`。
6. `EndAbility()`：清除计时器、解绑属性委托、按句柄移除恢复 GE，移除 `State.Recovering.Stamina`。
7. 本地玩家：`AGASPlayerController` 初始化 `UPredictedStaminaComponent` 并绑定 ASC；`GA_Dash_Base` 在 `CommitAbility()` 前调用 `NotifyPredictedSpend()`，显示值立即扣减并进入延迟；本地时间线按从 GA / GE CDO 读取的延迟与速率恢复；预测被拒绝、Commit 失败、死亡或显示回满时调用 `ResyncFromAbilitySystem()` 或结束时间线。
8. HUD：`W_PlayerStates` 的耐力条绑定 `OnPredictedStaminaChanged`，读取 `GetPredictedStamina()` / `GetPredictedMaxStamina()`，不再直接读取 ASC 的 `Stamina`。

## 资产

- 新增：`BP_GA_Recovering_Stamina`（`RecoverEffect = GE_Recovering_Stamina`）、`GE_Recovering_Stamina`、`BP_GA_Recovering_Stamina_Test`（蓝图验证资产）、`BP_AmmoPickUp`、`M_AmmoPickUp`；`FPSMap` 中放置了一个 `BP_AmmoPickUp` 实例。
- 更新：`BP_GASPlayerState`（`StartAbilities` 加入 `BP_GA_Recovering_Stamina`）、`BP_GASPlayerController`（初始化预测显示相关配置 / 保留验证节点）、`BP_GA_Dash`、`BP_GASCharacter`（保留早期恢复原型节点）、`W_PlayerStates`（耐力条改读预测组件）；`SM_Rifle`、`MI_PrototypeGrid_04`、`MI_Solid_Blue` 随编辑器保存有少量资源更新。
- 文档：`Docs/Design/Deferred-Decisions.md`、`Docs/Design/Elemental-Shooting-Design.md` 新增 / 更新。

## 验证与本版本边界

- C++ 通过 UBT 编译（`FPSEditor Win64 Development`，Target is up to date）；双人 PIE 仍需回归：服务器 / 客户端耐力恢复延迟与重置、死亡与满值结束、预测显示与预测拒绝回滚、Dash 后 HUD 表现、弹药拾取只作用于当前武器且不覆盖其他武器 UI。
- 本地预测是“显示时间线”，不是复制的 Stamina 属性；只有 `Dash` 已接入 `NotifyPredictedSpend()`，其他耐力消耗能力需要后续显式调用。
- 恢复 GE 参数解析目前只支持周期性、Stamina `AddBase`、CDO 可静态求值的修饰器；解析失败时预测组件保留回退参数（`RecoveryDelay = 2`、`RecoveryRatePerSecond = 10`）并记录警告。
- `BP_AmmoPickUp` 是蓝图原型：未开启复制，依赖本地重叠事件调用服务器权威的 `AddReserveAmmo()`，目前只适用于单人 / Listen Server 验证；`AmmoAmount` 默认值为 0，`SetAmmoAmount()` 与 `Respawn` 的显示恢复逻辑仍需确认；不支持丢弃 / 拾取整把武器。
- `BP_GASCharacter`、`BP_GASPlayerController` 中仍保留本轮验证用的恢复蓝图原型节点，`BP_GA_Recovering_Stamina_Test` 仍存在；正式链路以 C++ 能力与预测显示组件为准，这些原型应在下一版本清理或确认关闭，避免重复触发。
- 武器图标联动、数字键直选、丢弃 / 拾取整把武器、服务器端无射速校验与武器射线 TargetData 规范化等 v0.3.6 未完成项继续保持；弹药按 `Deferred-Decisions.md §3.1` 明确不做客户端预测。

## 后续路线

1. **下一版本：清理恢复原型并补全拾取闭环**：移除或关闭 `BP_GASCharacter` / `BP_GASPlayerController` 的恢复原型节点与 `BP_GA_Recovering_Stamina_Test`；完善 `BP_AmmoPickUp` 的复制、服务器权威、数值配置与重生显示；实现场景随机生成与拾取枪械（复用 `UnEquipWeapon()` / `EquipWeapon()`，补充备弹并按 `MaxReserveAmmo` 钳制）。
2. **规范化武器射线 TargetData**：当前传起点与方向的补丁方式仍会使首发偏移，下一版本规范化为 `WaitTargetData` / 视点同步方案。
3. **之后**：按 `Docs/Design/Elemental-Shooting-Design.md` 进入元素系统实现（`Element.Type.*`、`UElementComponent`、元素附着与两两反应、`GA_SpawnBlock` 障碍物），保持服务器权威与双端表现一致。
