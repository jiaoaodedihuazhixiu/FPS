# FPS-v0.3.5（2026.12.12）

> **本版本范围**：在 v0.3.4 的 PlayerState ASC 与武器技能生命周期架构上，完成 GAS 换弹闭环、弹匣 / 备弹数据拆分和独立弹药 UI，固定“输入 → 能力激活 → 双端蒙太奇 → 服务器结算 → 弹药复制 → UI 更新”的完整链路，为下一版本武器切换做准备。

## 源码

- **换弹输入与能力接入**：新增 `IA_Reload` 输入转发、`EFPSInputID::Reload`、`Ability.Weapon.Reload` 与 `State.Reloading`；`AGASCharacter` 将输入交给 `UCombat::Initiate_Reload()`，再由 ASC 按 InputID 激活 `GA_Reload`。
- **激活条件与状态互斥**：`UGA_Reload_Base` 采用 `InstancedPerActor + LocalPredicted`，从 `Spec->SourceObject` 获取本次武器并检查 `CanReload()`；换弹期间添加 `State.Reloading`，取消 Fire / Aim，Fire / Aim 也禁止在换弹状态下激活。
- **双端换弹表现**：本地控制端播放第一人称手臂与武器蒙太奇；服务器通过 `UAbilityTask_PlayMontageAndWait` 播放第三人称角色蒙太奇，以完成回调控制权威结算，打断或取消只结束能力，不修改弹药。
- **服务器权威结算**：`AWeapon::CanReload()` 要求弹匣未满且备弹大于零；`CommitReload()` 仅在服务器执行，按弹匣缺口与当前备弹的较小值补充弹匣、扣减备弹。
- **完整弹药数据模型**：新增 `CurrentReserveAmmo`、`StartingReserveAmmo`、`MaxReserveAmmo` 与 `MaxReserveMags`；服务器初始化弹药，`CurrentReserveAmmo` 通过 `COND_OwnerOnly` 仅向 Owner 复制。
- **统一弹药通知**：`AWeapon::NotifyAmmoChanged()` 统一广播旧弹药材质与新弹药 UI 所需的数据；开火、换弹、弹药复制和武器初始化复用同一通知出口。
- **独立弹药控件**：新增 `UReserveAmmo`，通过 `OnCurrentReserveAmmoChanged` 更新“弹匣数／备弹数”文本；Pawn 切换时解绑旧 Combat、绑定新 Combat，并主动请求当前武器数据。
- **初始化时序修正**：`InitializeWeaponWidgets()` 增加备弹委托初始推送；`AWeapon::BeginPlay()` 在完成弹药初始化后调用 `NotifyAmmoChanged()`，修复服务器进场显示 `30/0` 的问题。
- **相关修正**：修正 `ShootReticle::NativeTick` 的父类调用，以及全自动蒙太奇中的本地控制判断。

## GA_Reload 流程

1. `IA_Reload` → `AGASCharacter::Input_Reload()` → `UCombat::Initiate_Reload()` → `ASC->AbilityLocalInputPressed(Reload)`。
2. `CanActivateAbility()` 检查父类条件、`Spec->SourceObject` 中的 Weapon、WeaponData 和 `CanReload()`；`ActivateAbility()` 缓存本次 `ReloadingWeapon` / `ReloadingWeaponData`。
3. 本地控制端播放第一人称手臂和武器 ReloadMontage；非服务器客户端由第一人称蒙太奇结束本地预测能力。
4. 服务器以第三人称 `PlayMontageAndWait` Task 控制权威时长：`OnCompleted` 进入结算，`OnInterrupted` / `OnCancelled` 取消换弹。
5. 完成时服务器再次验证能力、武器与换弹条件，然后执行 `UsedAmmo = MagCapacity - AmmoInMag`、`AmmoToReload = Min(UsedAmmo, CurrentReserveAmmo)`，更新弹匣与备弹并结束能力。
6. `CommitReload()` 后调用 `NotifyAmmoChanged()`；服务器立即刷新 UI，客户端通过 `OnRep_Ammo()` / `OnRep_CurrentReserveAmmo()` 进入同一通知链路。
7. `OnAmmoCounterChanged` 更新 ShootReticle 的旧弹药材质，`OnCurrentReserveAmmoChanged` 更新 ReserveAmmo 文本；Pawn / 武器 / 控件初始化时由 `InitializeWeaponWidgets()` 补推当前值。

当前结算依赖服务器蒙太奇完成回调，不使用 `Event.Weapon.Reload` AnimNotify 作为补弹触发点。

## 资产

- 新增：`BP_GA_Reload`、`WBP_ReserveAmmo`。
- 更新：`BP_GASCharacter`、`ABP_ThirdPerson`、`WBP_Overlay`、`WBP_Shooter_Retical`、`M_UI_Base_AmmoCounter`。
- 更新步枪 / 手枪：`BP_Rifle`、`DA_Rifle`、`BP_Pistol`、`DA_Pistol`。
- 更新换弹蒙太奇：`AM_MM_Pistol_Reload`、`AM_MM_Rifle_Reload`、`AM_Weap_Rifle_Reload`。

## 验证与本版本边界

- Live Coding 编译通过。
- 双人 PIE 已验证服务器初始备弹从错误的 `30/0` 修正为 `30/30`。
- 当前仍以“同一时间只有一把装备武器”为前提；武器切换、切换时的技能 Handle 管理和武器图标联动尚未完成。
- 连续射击、换弹打断和多武器场景仍需在武器切换后继续回归。

## 后续路线

1. **下一版本：武器切换**：接通 `CycleWeapon` 输入与库存切换，整理武器技能 Handle、当前武器来源、换弹上下文和 UI 图标联动。
2. **随后收尾 v0.3.x**：实现 `GE_RecoverStamina`，处理冲刺后的回复延迟与速率；补充弹药拾取，按 `MaxReserveAmmo` 钳制并复用现有通知刷新 UI。
3. **进入元素设计**：完成上述基础战斗系统收尾后，正式开始元素系统设计。
