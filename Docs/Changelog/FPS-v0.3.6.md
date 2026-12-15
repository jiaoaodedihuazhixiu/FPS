# FPS-v0.3.6（2026.12.15）

> **本版本范围**：在 v0.3.5 的换弹闭环与弹药 UI 基础上，完成 GAS 武器切换闭环（滚轮轴输入 → LocalPredicted 能力激活 → 库存选枪 → 服务器权威换装与武器技能迁移 → 双端 Equip 蒙太奇 → 服务器驱动能力结束 → UI 即时刷新），并修正切枪时客户端动画丢失、切枪后 UI 不刷新和第二次切枪失败的问题。

## 源码

- **切枪输入与事件载荷**：`AGASCharacter` 用 `Triggered` 绑定轴输入 `IA_CycleWeapon`，`Input_CycleWeapon()` 取轴值符号得到 `Direction`；`UCombat::Initiate_CycleWeapon()` 在 `FScopedPredictionWindow` 中通过 `ASC->TriggerAbilityFromGameplayEvent()` 触发 `Event.Weapon.Cycle`，`FGameplayEventData::EventMagnitude` 携带 -1 / +1，随 `ServerTryActivateAbilityWithEventData` 复制到服务器。
- **切枪能力与标签**：新增 `UGA_CycleWeapon`（`InstancedPerActor + LocalPredicted + ReplicateNo`）、`EFPSInputID::CycleWeapon`、`Ability.Weapon.Cycle` / `State.Cycling` / `Event.Weapon.Cycle`；能力作为角色常驻能力加入 PlayerState 的 `StartAbilities`，不随武器技能 Handle 清除。
- **库存目标选择**：`UCombat::UpdateWeaponIndex()` 以 `CurrentWeapon` 在 `InventoryWeapons` 中的实际索引为基准循环 ±1 取模，跳过无效条目与当前武器；新增 `GetWeaponAtIndex()`；移除从未更新的 `CurrentInventoryIndex` 缓存，客户端预测端与服务器权威端结果一致，修复第二次切枪返回 `INDEX_NONE` 的问题。
- **权威换装与技能迁移**：新增 `UCombat::UnEquipWeapon()`；`EquipWeapon()` 在两端设置并挂载新武器、主动刷新 UI，服务器端移除旧武器技能并 `GrantWeaponAbilities()` 授予新武器 Fire / Aim / Reload（`Spec.SourceObject` = 新武器）；`AWeapon::DetachFromOwingPawn()` 停止武器蒙太奇、解绑并隐藏第一 / 第三人称 Mesh。
- **双端表现与生命周期**：`PlayFirstPersonMontage()` 在本地控制端播放 `FirstPersonMontages.EquipMontage`；`PlayThirdPersonMontage()` 仅在服务器用 `PlayMontageAndWait` 播放 `ThirdPersonMontages.EquipMontage`；客户端激活后不再自行 `EndAbility`，保持激活等待服务器的 `ClientEndAbility` / `ClientCancelAbility`；`EndAbility()` 用缓存的 `CyclingWeaponData` 停止第一人称蒙太奇；`OnServerCycleCompleted()` 改为 `bWasCancelled=false`；第一人称播放失败不再取消能力。
- **状态互斥**：切枪激活时添加 `State.Cycling`，取消当前 Fire / Aim / Reload；Fire / Aim / Reload 均以 `State.Cycling` 作为 `ActivationBlockedTags`（Aim / Reload 原已有，Fire 本次新增）。
- **UI 即时刷新**：`EquipWeapon()` 内调用 `InitializeWeaponWidgets()`，避免预测端 RepNotify 被跳过、Listen Server 主机无 RepNotify 导致 UI 停留在旧弹药；`OnRep_CurrentWeapon()` 保留用于非预测端 / 预测不一致时的挂载与刷新。
- **换弹生命周期统一**：`GA_Reload_Base::PlayFirstPersonMontage()` 移除第一人称蒙太奇结束回调与失败时取消能力的逻辑，`EndAbility()` 在本地控制端混出残留的第一人称手臂 / 武器换弹蒙太奇；能力统一由服务器结束并复制到客户端。

## GA_CycleWeapon 流程

1. 鼠标滚轮轴 → `IA_CycleWeapon` → `AGASCharacter::Input_CycleWeapon(Value)`（轴值转 ±1）→ `UCombat::Initiate_CycleWeapon(Direction)` → `TriggerAbilityFromGameplayEvent`，payload 随激活 RPC 发往服务器。
2. `CanActivateAbility()` 检查父类条件、Avatar / Combat / CurrentWeapon 有效及 `CanCycleWeapon()`（库存多于一把且存在另一把带 `WeaponData` 的有效武器）。
3. `ActivateAbility()` 提交能力、读取 `EventMagnitude` 方向；`UpdateWeaponIndex()` 按 `CurrentWeapon` 的实际库存位置循环查找，`GetWeaponAtIndex()` 取目标并校验非当前武器、`WeaponData` 有效。
4. `UnEquipWeapon(OldWeapon)` → `EquipWeapon(NewWeapon)`：旧武器解绑隐藏、旧技能移除（仅服务器）；新武器设置挂载、UI 刷新（两端）、新技能授予（仅服务器，`Spec.SourceObject` 指向新武器）。
5. 本地控制端播放第一人称 EquipMontage；服务器播放第三人称 EquipMontage 并由 `PlayMontageAndWait` 回调驱动结束；客户端不自行结束，等待服务器复制结束 / 取消。
6. `EndAbility()`：本地控制端停止本次第一人称 EquipMontage（0.1s 混出），清理缓存，移除 `State.Cycling`；切换结果已提交，蒙太奇取消不回滚武器。
7. UI：`InitializeWeaponWidgets()` 广播准星（`OnReticleChanged`）、旧弹药材质（`OnAmmoCounterChanged`）与备弹文本（`OnCurrentReserveAmmoChanged`），`EquipWeapon()` 后立即刷新。

## 资产

- 新增：`BP_GA_CycleWeapon`。
- 更新：`BP_GASCharacter`（默认武器库存配置步枪 / 手枪，切枪轴输入）、`BP_GASPlayerState`（`StartAbilities` 加入 `BP_GA_CycleWeapon`）。
- 沿用已有：`IA_CycleWeapon`（`IMC_GASInput` 绑定 `MouseWheelAxis`）、步枪 / 手枪 `DA_*` 中的 `FirstPersonMontages.EquipMontage` / `ThirdPersonMontages.EquipMontage` 与对应 Equip 蒙太奇资产。

## 验证与本版本边界

- C++ 编译通过（UHT + UBT）；双人 PIE 需回归：客户端与主机视角的第一 / 第三人称 Equip 蒙太奇、切枪后弹药 / 准星 / 备弹 UI 即时刷新、连续多次切换、切枪期间开火被阻挡。
- 武器图标联动、拾取换枪、备弹补充尚未实现。
- 客户端预测在服务器拒绝激活时不会自动回滚 `CurrentWeapon`（GAS 预测不覆盖普通复制属性）；切换时长仍以服务器第三人称蒙太奇完成回调为准，不使用 AnimNotify。
- Dash 与 Cycle 的互斥规则未定义，Cycle 当前仅被 `State.Dead` 阻挡。

## 后续路线

1. **下一版本：耐力回复 GE**：实现 `GE_RecoverStamina`，处理冲刺消耗后的回复延迟与回复速率。
2. **下一版本：场景随机生成与拾取枪械**：实现场景随机生成枪械与拾取，把拾取武器设为 `CurrentWeapon` 并补充 `CurrentReserveAmmo`（按 `MaxReserveAmmo` 钳制、复用 `NotifyAmmoChanged()` 刷新 UI）。
3. **下一版本：规范武器射线检测的 TargetData**：当前以传起点与方向的补丁方式临时止血，首发仍可能偏，下一版本规范化为 `WaitTargetData` / 视点同步方案。
4. 上述完成后收尾 v0.3.x 基础战斗系统，再进入元素系统设计。
