# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.9** + **GameplayAbilitySystem** 的第一人称射击项目，采用 **C++ 主干 + 蓝图表现与数据配置** 的混合架构，作为学习与作品集项目维护。

项目重点不只是完成射击玩法，也包括 GAS 能力生命周期、属性与效果结算、服务器权威、本地预测，以及 Pawn 销毁后玩家状态如何保留等工程实践。

## 项目现状

当前项目已经包含以下主要系统：

1. **第一人称角色与控制**：第一人称相机、手臂与第三人称 Mesh 分离；Enhanced Input 支持移动、视角、跳跃、蹲伏、开火、瞄准、换弹与冲刺；
2. **武器、射击与换弹**：武器 Actor 管理第一 / 第三人称网格、挂载、弹匣 / 备弹与武器数据；GAS 开火框架支持半自动与全自动模式，包含射线检测、服务器伤害结算、射速限制、蒙太奇、枪口与命中表现；GAS 换弹框架包含双端蒙太奇、服务器结算与弹药复制；
3. **GAS 能力与属性**：瞄准、冲刺、死亡等能力统一使用 `UGA_Base`；`BaseAttributeSet` 包含 Health / Stamina / WalkSpeed / DamageMultiplier 四组属性，GameplayEffect 负责伤害、消耗、冷却和重生属性重置；
4. **玩家状态跨 Pawn 保留**：ASC 与 AttributeSet 归属 `AGASPlayerState`，`OwnerActor` 为 PlayerState、`AvatarActor` 为当前 Character；基础技能、属性与冷却不再跟随旧 Pawn 一起销毁；
5. **死亡与重生**：Health 归零触发 `Ability.Death`，通过死亡 GE 添加 `State.Dead`；角色执行布娃娃、掉枪、输入屏蔽与死亡相机，随后由 GameMode 销毁旧 Pawn、选择 PlayerStart、生成并 Possess 新 Pawn，再通过 Reset GE 恢复属性；
6. **技能生命周期管理**：角色基础技能由 PlayerState 在初始化时授予一次；武器技能由 `UCombat` 在装备时授予，并通过 `FGameplayAbilitySpecHandle` 数组记录，在死亡清理旧武器时移除，避免重生后重复授予 Fire / Aim / Reload；
7. **战斗 UI 与动画**：包含准星、旧弹药材质计数、独立“弹匣数／备弹数”控件和属性显示；动画侧包含 Aim Offset、原地转身、FABRIK 持枪 IK 与瞄准 FOV；UI 基础层正在向 Widget / WidgetController 分离的方向整理。

## 当前版本：FPS-v0.3.5（2026.12.12）

本版本在 v0.3.4 的 PlayerState ASC 与武器技能生命周期架构上，完成 **GAS 换弹闭环、弹匣 / 备弹数据拆分，以及独立弹药 UI**。核心目标是把“输入 → 能力激活 → 双端蒙太奇 → 服务器结算 → 属性复制 → UI 更新”的完整链路固定下来，为下一版本的武器切换做准备。详细记录见 [Docs/Changelog/FPS-v0.3.5.md](Docs/Changelog/FPS-v0.3.5.md)。

### 本版本新内容与修正

1. **换弹输入与能力接入**：新增 `IA_Reload` 输入转发、`EFPSInputID::Reload`、`Ability.Weapon.Reload` 与 `State.Reloading`；角色将换弹输入交给 `UCombat`，再由 ASC 按 InputID 激活武器技能中的 `GA_Reload`；
2. **服务器权威换弹结算**：`AWeapon` 新增 `CanReload()` / `CommitReload()`，只有弹匣未满且存在备弹时才允许换弹；服务器按“弹匣缺口”和“当前备弹”的较小值补弹，客户端不直接修改最终弹药；
3. **完整弹药数据模型**：在原有 `AmmoInMag` / `MagCapacity` 基础上增加 `CurrentReserveAmmo`、`StartingReserveAmmo`、`MaxReserveAmmo` 与 `MaxReserveMags`；服务器初始化弹匣和备弹，`CurrentReserveAmmo` 仅向 Owner 复制；
4. **双端换弹表现**：本地控制端播放第一人称手臂与武器换弹蒙太奇，服务器通过第三人称蒙太奇 Task 控制权威换弹时长；蒙太奇完成才结算，打断或取消只结束能力，不修改弹药；
5. **能力状态互斥**：换弹激活时附加 `State.Reloading`，并取消当前 Fire / Aim；Fire 与 Aim 均禁止在换弹状态下激活，避免开火、瞄准和换弹同时占用角色状态；
6. **统一弹药通知**：`AWeapon::NotifyAmmoChanged()` 统一广播旧弹药材质所需的弹匣数据，以及新 UI 所需的“弹匣当前值 / 备弹值”；开火、换弹、弹药复制和武器初始化均复用这一出口；
7. **独立弹药控件**：新增 `UReserveAmmo` / `WBP_ReserveAmmo`，采用“武器图标＋弹匣弹药／备弹”布局；`OnCurrentReserveAmmoChanged` 负责驱动文本，控件在 Pawn 切换时解绑旧 Combat、绑定新 Combat，并主动请求当前武器数据；
8. **初始化时序修正**：`InitializeWeaponWidgets()` 补充备弹委托的初始推送，武器 `BeginPlay()` 在完成弹药初始化后再次调用 `NotifyAmmoChanged()`，修正服务器先收到默认备弹 `0`、随后没有收到初始化结果而导致进场显示 `30/0` 的问题；
9. **相关修正与资产**：修正 `ShootReticle::NativeTick` 的父类调用及全自动蒙太奇的本地控制判断；新增 `BP_GA_Reload`，更新步枪 / 手枪数据资产、换弹蒙太奇、`WBP_Overlay` 与相关战斗 UI。

### GA_Reload 全流程

#### 1. 输入进入 ASC

```text
IA_Reload
→ AGASCharacter::Input_Reload()
→ UCombat::Initiate_Reload()
→ ASC->AbilityLocalInputPressed(Reload)
→ UGA_Reload_Base
```

`UCombat` 在转发前检查 ASC、当前武器和 `Weapon->CanReload()`，避免弹匣已满或没有备弹时向能力系统发送无效输入。

#### 2. 激活条件与状态互斥

`UGA_Reload_Base::CanActivateAbility()` 先执行父类检查，再从当前 `FGameplayAbilitySpec::SourceObject` 取回本次技能所属的武器，确认 Weapon、WeaponData 均有效，并再次检查 `CanReload()`。

能力采用 `InstancedPerActor + LocalPredicted`，激活期间给 Owner 添加 `State.Reloading`；`State.Dashing` / `State.Dead` 会阻止换弹，换弹激活则取消 Fire / Aim，形成明确的战斗状态边界。

#### 3. 缓存本次换弹上下文

`ActivateAbility()` 将 `Spec->SourceObject` 缓存为 `ReloadingWeapon`，同时缓存 `ReloadingWeaponData`。后续蒙太奇选择、完成校验和弹药结算都使用同一把武器，避免流程中重复查找数据来源。

#### 4. 本地端播放第一人称表现

本地控制端播放 WeaponData 中配置的第一人称手臂 ReloadMontage，并同步播放武器 ReloadMontage。非服务器客户端在第一人称蒙太奇结束时结束本地预测能力；如果本地蒙太奇资源、Mesh 或 AnimInstance 无效，则取消本地预测能力，服务器是否结算仍由其第三人称蒙太奇 Task 决定。

#### 5. 服务器控制权威换弹时长

服务器使用 `UAbilityTask_PlayMontageAndWait` 播放第三人称角色蒙太奇，同时播放第三人称武器蒙太奇：

- `OnCompleted` → `OnServerReloadCompleted()`；
- `OnInterrupted` / `OnCancelled` → `OnServerReloadCancelled()`；
- 主机的第一人称蒙太奇只负责本地表现，服务器第三人称蒙太奇才负责推动权威换弹流程。

当前结算依赖蒙太奇完成回调，而不是 `Event.Weapon.Reload` AnimNotify；换弹被打断时不会补入弹药。

#### 6. 服务器完成弹药结算

蒙太奇完成后，服务器再次确认能力仍激活、武器与 WeaponData 有效且仍满足 `CanReload()`，然后执行：

```text
UsedAmmo     = MagCapacity - AmmoInMag
AmmoToReload = Min(UsedAmmo, CurrentReserveAmmo)
AmmoInMag           += AmmoToReload
CurrentReserveAmmo  -= AmmoToReload
```

结算由 `CommitReload()` 在服务器执行，完成后结束服务器能力；取消路径不调用 `CommitReload()`。

#### 7. 复制与 UI 更新

`CommitReload()` 调用 `NotifyAmmoChanged()`，服务器立即刷新本地 UI；客户端通过 `OnRep_Ammo()` / `OnRep_CurrentReserveAmmo()` 收到复制结果后，也进入同一个通知出口：

```text
NotifyAmmoChanged
├─ OnAmmoCounterChanged        →  ShootReticle 的旧弹药材质
└─ OnCurrentReserveAmmoChanged →  ReserveAmmo 的“弹匣数／备弹数”文本
```

武器切换、Pawn 切换或控件晚于武器初始化时，`InitializeWeaponWidgets()` 会再推送一次当前值，避免 UI 停留在默认文本。

### 当前边界

- 当前仍以“同一时间只有一把装备武器”为前提，库存中尚未完成武器切换、切换时的技能 Handle 管理，以及武器图标与当前武器的完整联动；
- 换弹以服务器蒙太奇完成时间为准，尚未改为 AnimNotify 精确结算；连续射击、换弹打断和多武器场景仍需在武器切换后继续回归；
- 双人 PIE 已验证服务器初始备弹从错误的 `30/0` 修正为 `30/30`；客户端与服务器后续仍共用同一套复制和通知链路。

### 后续路线

1. **下一版本：武器切换**：接通 `CycleWeapon` 输入与库存武器切换，整理切换时的武器技能 Handle、当前武器来源、换弹上下文和 UI 武器图标联动；
2. **随后收尾 v0.3.x**：实现 `GE_RecoverStamina`，明确冲刺消耗后的回复延迟与回复速率；补充弹药拾取，将拾取量写入 `CurrentReserveAmmo`、按 `MaxReserveAmmo` 钳制，并复用现有弹药通知刷新 UI；
3. **进入元素设计**：武器切换、耐力回复和弹药拾取完成后，结束 v0.3.x 的基础战斗系统收尾，正式开始元素系统设计。

历史版本说明见 [CHANGELOG.md](CHANGELOG.md)（索引）与 [Docs/Changelog/](Docs/Changelog/)（逐版本详情）。

## 分支说明

| 分支 | 实现方式 | 定位 |
| --- | --- | --- |
| `main` | 蓝图主导：武器管理组件、动画蓝图、GAS 能力均在蓝图里搭建 | 日常开发主线 |
| **`cpp-dominant`** | **C++ 主导**：武器的挂载、可见性、Owner 驱动的复制时序全部在 C++ 层实现，蓝图只负责填数据 | 技术参考分支，不合并进 `main` |
| **版本分支（如 `v0.3.5`）** | 对应阶段的完整代码、资产与文档 | 版本开发与回溯 |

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
