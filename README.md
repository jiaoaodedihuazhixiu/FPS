# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.9** + **GameplayAbilitySystem** 的第一人称射击项目，采用 **C++ 主干 + 蓝图表现与数据配置** 的混合架构，作为学习与作品集项目维护。

项目重点不只是完成射击玩法，也包括 GAS 能力生命周期、属性与效果结算、服务器权威、本地预测，以及 Pawn 销毁后玩家状态如何保留等工程实践。

## 项目现状

当前项目已经包含以下主要系统：

1. **第一人称角色与控制**：第一人称相机、手臂与第三人称 Mesh 分离；Enhanced Input 支持移动、视角、跳跃、蹲伏、开火、瞄准、换弹、冲刺与切枪；
2. **武器、射击、换弹与切换**：武器 Actor 管理第一 / 第三人称网格、挂载、弹匣 / 备弹与武器数据；GAS 开火框架支持半自动与全自动模式，包含射线检测、服务器伤害结算、射速限制、蒙太奇、枪口与命中表现；GAS 换弹框架包含双端蒙太奇、服务器结算与弹药复制；GAS 切枪框架按复制库存循环切换当前武器，服务器权威执行装备与武器技能移除 / 授予，本地预测端负责即时挂载与第一人称表现，切换后立即刷新弹药与准星 UI；
3. **GAS 能力与属性**：瞄准、冲刺、死亡、切枪等能力统一使用 `UGA_Base`；`BaseAttributeSet` 包含 Health / Stamina / WalkSpeed / DamageMultiplier 四组属性，GameplayEffect 负责伤害、消耗、冷却和重生属性重置；
4. **玩家状态跨 Pawn 保留**：ASC 与 AttributeSet 归属 `AGASPlayerState`，`OwnerActor` 为 PlayerState、`AvatarActor` 为当前 Character；基础技能、属性与冷却不再跟随旧 Pawn 一起销毁；
5. **死亡与重生**：Health 归零触发 `Ability.Death`，通过死亡 GE 添加 `State.Dead`；角色执行布娃娃、掉枪、输入屏蔽与死亡相机，随后由 GameMode 销毁旧 Pawn、选择 PlayerStart、生成并 Possess 新 Pawn，再通过 Reset GE 恢复属性；
6. **技能生命周期管理**：角色基础技能（切枪、冲刺、死亡）由 PlayerState 初始化时授予一次；武器技能（Fire / Aim / Reload）由 `UCombat` 在装备时授予，并通过 `FGameplayAbilitySpecHandle` 数组记录，在切枪、换枪、死亡清理旧武器时移除；`GA_CycleWeapon` 作为角色常驻能力，不随旧武器的技能 Handle 一起清除，避免切换途中取消自身或重生后重复授予；
7. **战斗 UI 与动画**：包含准星、旧弹药材质计数、独立“弹匣数／备弹数”控件和属性显示；切枪后由 `InitializeWeaponWidgets()` 立即推送新武器的弹药材质、准星与备弹数据；动画侧包含 Aim Offset、原地转身、FABRIK 持枪 IK、瞄准 FOV 与步枪 / 手枪的装备蒙太奇；UI 基础层正在向 Widget / WidgetController 分离的方向整理。

## 当前版本：FPS-v0.3.6（2026.12.15）

本版本在 v0.3.5 的换弹闭环与弹药 UI 基础之上，完成 **GAS 武器切换闭环**：从滚轮轴输入、能力激活、库存选枪、服务器权威换装与武器技能迁移，到双端 Equip 蒙太奇、服务器驱动能力结束和切换后的 UI 即时刷新，形成一条可重复切换的完整链路；同时修正了切枪时客户端动画丢失、切枪后 UI 不刷新，以及只能切换一次的问题。详细记录见 [Docs/Changelog/FPS-v0.3.6.md](Docs/Changelog/FPS-v0.3.6.md)。

### 本版本新内容与修正

1. **切枪输入与方向载荷**：`IA_CycleWeapon`（鼠标滚轮轴）以 `Triggered` 事件绑定；`AGASCharacter::Input_CycleWeapon(Value)` 取轴值符号得到 `Direction`；`UCombat::Initiate_CycleWeapon(Direction)` 构造带 `EventMagnitude` 的 `FGameplayEventData`，在 `FScopedPredictionWindow` 内通过 `ASC->TriggerAbilityFromGameplayEvent()` 激活能力，payload 随 `ServerTryActivateAbilityWithEventData` 一起发送到服务器；
2. **切枪能力与标签**：新增 `UGA_CycleWeapon`（`InstancedPerActor + LocalPredicted`）、`EFPSInputID::CycleWeapon`、原生标签 `Ability.Weapon.Cycle` / `State.Cycling` / `Event.Weapon.Cycle`；`BP_GA_CycleWeapon` 加入 PlayerState 的 `StartAbilities`，作为角色常驻能力；`BP_GASCharacter` 的默认库存配置步枪与手枪两把武器；
3. **库存目标选择**：`UCombat::UpdateWeaponIndex(Direction)` / `GetWeaponAtIndex()` 以 `CurrentWeapon` 在复制库存 `InventoryWeapons` 中的实际位置为基准，按 ±1 循环取模查找下一把有效武器，跳过无效条目与当前武器；不维护未复制的本地索引缓存，客户端预测端与服务器权威端计算出同一个目标，顺带修复了原索引缓存从不更新导致第二次切枪失败的问题；
4. **服务器权威换装与武器技能迁移**：`UnEquipWeapon()` 两端解绑旧武器的第一 / 第三人称网格并停止武器蒙太奇，服务器额外移除旧武器技能 Handle；`EquipWeapon()` 两端设置 `CurrentWeapon`、挂载新武器并主动刷新 UI，服务器额外调用 `GrantWeaponAbilities()` 授予新武器的 Fire / Aim / Reload 技能（`Spec.SourceObject` 指向新武器）；`CurrentWeapon` 继续通过 `ReplicatedUsing=OnRep_CurrentWeapon` 下发，非预测端与预测不一致时由 `OnRep` 完成旧枪解绑、新枪挂载与 UI 刷新；
5. **双端蒙太奇与服务器驱动生命周期**：本地控制端播放新武器的第一人称 `FirstPersonMontages.EquipMontage`；服务器通过 `UAbilityTask_PlayMontageAndWait` 播放 `ThirdPersonMontages.EquipMontage`（由 ASC 的蒙太奇复制同步给其他端），并以 `OnCompleted` / `OnInterrupted` / `OnCancelled` 驱动能力结束；客户端播放完第一人称后不再自行 `EndAbility`（原先会向服务器发送 `ServerCancelAbility`，把服务器刚创建的第三人称任务取消，同时本地 `EndAbility` 也会停掉第一人称蒙太奇），而是保持 `State.Cycling` 等待服务器的 `ClientEndAbility` / `ClientCancelAbility`；第一人称表现缺失只跳过表现，不再取消权威流程；`OnServerCycleCompleted` 改为以 `bWasCancelled=false` 结束能力；
6. **切枪期间状态互斥**：切枪激活期间附加 `State.Cycling` 并取消当前 Fire / Aim / Reload；Fire / Aim / Reload 均禁止在 `State.Cycling` 期间激活（Fire 本次新增该阻挡条件）；
7. **UI 即时刷新修正**：预测客户端在本地先把 `CurrentWeapon` 写成新武器，服务器复制同一个值时 UE 会因为“接收前后值相同”跳过 RepNotify；Listen Server 主机也不会对自己触发 RepNotify。因此 `InitializeWeaponWidgets()` 改为在 `EquipWeapon()` 中主动调用，切枪后弹药材质计数、准星与“弹匣数／备弹数”文本立即刷新，不再等开一枪后的弹药 `OnRep` 顺带刷新；
8. **换弹生命周期统一**：`GA_Reload_Base` 不再由客户端第一人称蒙太奇结束预测能力，改由服务器结束并复制；客户端在 `EndAbility` 中把残留的第一人称手臂 / 武器换弹蒙太奇按 0.1s 混出，与切枪保持同一套客户端预测生命周期约定。

### GA_CycleWeapon 全流程

#### 1. 输入进入 ASC

```text
鼠标滚轮（MouseWheelAxis）
→ IA_CycleWeapon（Axis1D，Triggered）
→ AGASCharacter::Input_CycleWeapon(Value)      // 取轴值符号：负值 → -1，正值 → +1
→ UCombat::Initiate_CycleWeapon(Direction)
→ ASC->TriggerAbilityFromGameplayEvent(
      Spec->Handle, AbilityActorInfo, Event.Weapon.Cycle, Payload, *ASC)
   Payload.EventMagnitude = Direction
```

`UCombat` 先检查 `Direction`、ASC 与按 `EFPSInputID::CycleWeapon` 找到的能力 Spec，然后在 `FScopedPredictionWindow` 中触发能力。`GA_CycleWeapon` 采用 `LocalPredicted`：本地客户端立即预测激活一次，同一份 payload 经 `ServerTryActivateAbilityWithEventData` 随激活 RPC 到服务器（`EventMagnitude` 即切换方向，按头文件约定 -1 为上一把、+1 为下一把）。

#### 2. 激活条件与状态边界

`UGA_CycleWeapon` 为 `InstancedPerActor + LocalPredicted + ReplicateNo`：

- 资产标签 `Ability.Weapon.Cycle`，激活期间给 Owner 添加 `State.Cycling`；
- `State.Dead` 阻止激活；激活时通过 `CancelAbilitiesWithTag` 取消当前 Fire / Aim / Reload；
- `CanActivateAbility()` 在父类检查之后确认 Avatar 是 `AGASCharacter`、`UCombat` 与 `CurrentWeapon` 有效，并且 `Combat->CanCycleWeapon()` 为真（库存多于一把，且存在另一把带 `WeaponData` 的有效武器）。

#### 3. 选择目标武器（双端一致）

`ActivateAbility()` 先提交能力，缓存 `OldWeapon`，从 `TriggerEventData->EventMagnitude` 读取范围为 `±1` 的方向，然后：

```text
NextIndex = Combat->UpdateWeaponIndex(Direction)
NewWeapon = Combat->GetWeaponAtIndex(NextIndex)
```

`UpdateWeaponIndex()` 不依赖本地索引缓存，而是用 `InventoryWeapons.IndexOfByKey(CurrentWeapon)` 取得当前武器在库存中的真实位置，再从 `Offset = 1..N` 循环取模查找候选：跳过无效条目和当前武器，返回第一把有效武器。`CurrentWeapon` 与 `InventoryWeapons` 都是复制属性，因此客户端预测端与服务器权威端会算出同一个 `NextIndex`。随后校验 `NewWeapon` 有效、不同于 `OldWeapon` 且 `NewWeapon->WeaponData` 有效，否则结束能力。

#### 4. 执行装备（客户端预测 + 服务器权威）

```text
Combat->UnEquipWeapon(OldWeapon)
├─ 两端：OldWeapon->DetachFromOwingPawn()
│        停止武器 Mesh 蒙太奇、解绑并隐藏第一 / 第三人称 Mesh
└─ 仅服务器：RemoveWeaponAbilities()（按 Handle 清除旧武器 Fire / Aim / Reload）

Combat->EquipWeapon(NewWeapon)
├─ 两端：CurrentWeapon = NewWeapon
├─ 两端：NewWeapon->AttachToOwingPawn()
│        按本地控制决定 FP / TP 可见性，挂到角色对应 Mesh 的 GripPoints 插槽
├─ 两端：InitializeWeaponWidgets()（立即刷新准星、弹药与备弹 UI）
└─ 仅服务器：GrantWeaponAbilities(NewWeapon)
         先移除旧 Handle，再按 WeaponData->AbilitiesToGrant 授予 Fire / Aim / Reload，
         FGameplayAbilitySpec::SourceObject = 新武器，并把新 Handle 记入 CurrentWeaponAbilityHandles
```

`GA_CycleWeapon` 本身由 PlayerState 在 `StartAbilities` 中授予一次，不在 `CurrentWeaponAbilityHandles` 里，因此服务器清理旧武器技能时不会把正在执行的切枪能力一起清除。客户端的 `UnEquipWeapon()` / `EquipWeapon()` 只做本地挂载与表现，不直接修改技能列表；武器技能的授予 / 移除通过 ASC 复制到客户端。服务器的 `CurrentWeapon` 是权威结果，经 `OnRep_CurrentWeapon` 下发到非预测端（或预测不一致时），`OnRep` 会解绑旧枪、挂载新枪、调用 `WeaponReplicated()` 并刷新 UI。

#### 5. 双端表现

- **第一人称（本地控制端）**：`PlayFirstPersonMontage(NewWeaponData)` 把 `FirstPersonMontages.EquipMontage` 播放到角色 `FirstPersonArms` 的 AnimInstance 上。缺少蒙太奇资源、Mesh 或 AnimInstance 时只跳过表现，不再调用 `EndAbility`，避免取消权威切枪流程；
- **第三人称（仅服务器）**：`PlayThirdPersonMontage(NewWeaponData)` 用 `UAbilityTask_PlayMontageAndWait` 播放 `ThirdPersonMontages.EquipMontage`（`bStopWhenAbilityEnds=true`），蒙太奇数据由 ASC 的 `RepAnimMontageInfo` 复制给其他客户端；
- **客户端不自行结束能力**：服务器激活成功后客户端播放完第一人称蒙太奇只返回，能力保持激活、`State.Cycling` 持续存在，等待服务器的 `ClientEndAbility` / `ClientCancelAbility`。这样既不会用 `ServerCancelAbility` 取消服务器刚创建的第三人称任务，也不会由本地 `EndAbility` 立即停掉第一人称蒙太奇。

#### 6. 能力结束与清理

- 服务器 `OnCompleted` → `OnServerCycleCompleted()` → `EndAbility(..., /*bReplicateEndAbility*/true, /*bWasCancelled*/false)`；
- 服务器 `OnInterrupted` / `OnCancelled` → `OnServerCycleCancelled()` → `EndAbility(..., true, true)`；
- 服务器的 `EndAbility` 通过 `ReplicateEndOrCancelAbility` 向远程 Owner 发送 `ClientEndAbility` / `ClientCancelAbility`；
- 两端的 `EndAbility` 重写在本地控制时用缓存的 `CyclingWeaponData` 找到本次第一人称 EquipMontage，若仍在播放则按 0.1s 混出，清空缓存，最后 `Super::EndAbility()` 移除 `State.Cycling` 等激活标签与任务；
- 切换结果已在第 4 步提交，蒙太奇被取消或打断只清理表现，不回滚 `CurrentWeapon` 与武器技能。

#### 7. 复制与 UI 更新

```text
InitializeWeaponWidgets()
├─ OnReticleChanged            → ShootReticle 切换到新武器的准星动态材质
├─ OnAmmoCounterChanged        → ShootReticle 更新当前弹匣 / 弹匣容量材质参数
└─ OnCurrentReserveAmmoChanged → ReserveAmmo 更新“弹匣数／备弹数”文本
```

`InitializeWeaponWidgets()` 有两个调用时机：`EquipWeapon()` 之后（预测客户端与 Listen Server 主机立即刷新）和 `OnRep_CurrentWeapon()` 中（非预测端及预测被服务器纠正时）。本版本暂不更新武器图标。

### 当前边界

- 武器图标尚未随当前武器联动（`ReserveAmmo` 目前只更新弹药数字与图标显隐，切枪不换图标）；
- 切换时长以服务器第三人称 EquipMontage 的完成回调为准，不使用 AnimNotify；两端第一 / 第三人称蒙太奇长度不同时，客户端第一人称会在服务器结束时按 0.1s 混出，不保证完整播完；
- 客户端预测的装备结果以 `CurrentWeapon` 复制为准；若服务器拒绝激活（如死亡或状态互斥造成的竞争时序），客户端本地已写入的 `CurrentWeapon` 不会被自动回滚（GAS 预测不会自动回滚普通复制属性），需要后续用权威状态重置或强制同步补齐；
- 目前只支持库存循环切换，不支持数字键直接选枪、丢弃 / 拾取与备弹补充；Dash 与 Cycle 的互斥规则尚未定义，Cycle 当前只被 `State.Dead` 阻挡；
- 验证状态：本次 C++ 改动已通过 UHT / UBT 编译；双人 PIE 发版前需回归客户端与主机视角的第一 / 第三人称 Equip 蒙太奇、切枪后弹药 / 准星 / 备弹 UI 即时刷新、连续多次切换、以及切枪期间开火被阻挡。

### 后续路线

1. **下一版本：耐力回复 GE**：实现 `GE_RecoverStamina`，衔接冲刺 `Data.Cost.Dash` 的消耗，明确冲刺后的回复延迟与回复速率（周期 GameplayEffect + SetByCaller / 数据资产配置，并在属性钳制范围内回到 `MaxStamina`），避免耐力消耗后无法恢复；
2. **下一版本：场景随机生成与拾取枪械**：在关卡中按生成点随机生成可拾取枪械（服务器权威生成 / 销毁）；角色拾取后把拾取武器设为 `CurrentWeapon`，复用 `UnEquipWeapon()` / `EquipWeapon()` 完成旧武器解绑、新武器挂载与武器技能移除 / 授予，并同步双端蒙太奇；拾取时为武器补充 `CurrentReserveAmmo`（备弹），按 `MaxReserveAmmo` 钳制，复用 `NotifyAmmoChanged()` 刷新弹药 / 准星 UI；
3. **下一版本：完善武器射线检测的TargetData**：当前是传起点与反向，第一发必歪，目前只是打了个补丁临时止血，下一版本尝试规范化；
4. **之后**：完成上述两项后结束 v0.3.x 基础战斗系统收尾，开始元素系统设计。

历史版本说明见 [CHANGELOG.md](CHANGELOG.md)（索引）与 [Docs/Changelog/](Docs/Changelog/)（逐版本详情）。

## 分支说明

| 分支 | 实现方式 | 定位 |
| --- | --- | --- |
| `main` | 蓝图主导：武器管理组件、动画蓝图、GAS 能力均在蓝图里搭建 | 日常开发主线 |
| **`cpp-dominant`** | **C++ 主导**：武器的挂载、可见性、Owner 驱动的复制时序全部在 C++ 层实现，蓝图只负责填数据 | 技术参考分支，不合并进 `main` |
| **版本分支（如 `v0.3.6`）** | 对应阶段的完整代码、资产与文档 | 版本开发与回溯 |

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
