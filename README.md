# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.9** + **GameplayAbilitySystem** 的第一人称射击项目，采用 **C++ 主干 + 蓝图表现与数据配置** 的混合架构，作为学习与作品集项目维护。

项目重点不只是完成射击玩法，也包括 GAS 能力生命周期、属性与效果结算、服务器权威、本地预测，以及 Pawn 销毁后玩家状态如何保留等工程实践。

## 项目现状

当前项目已经包含以下主要系统：

1. **第一人称角色与控制**：第一人称相机、手臂与第三人称 Mesh 分离；Enhanced Input 支持移动、视角、跳跃、蹲伏、开火、瞄准与冲刺；
2. **武器与射击**：武器 Actor 管理第一 / 第三人称网格、挂载、弹药与武器数据；GAS 开火框架支持半自动与全自动模式，包含射线检测、服务器伤害结算、射速限制、蒙太奇、枪口与命中表现；
3. **GAS 能力与属性**：瞄准、冲刺、死亡等能力统一使用 `UGA_Base`；`BaseAttributeSet` 包含 Health / Stamina / WalkSpeed / DamageMultiplier 四组属性，GameplayEffect 负责伤害、消耗、冷却和重生属性重置；
4. **玩家状态跨 Pawn 保留**：ASC 与 AttributeSet 归属 `AGASPlayerState`，`OwnerActor` 为 PlayerState、`AvatarActor` 为当前 Character；基础技能、属性与冷却不再跟随旧 Pawn 一起销毁；
5. **死亡与重生**：Health 归零触发 `Ability.Death`，通过死亡 GE 添加 `State.Dead`；角色执行布娃娃、掉枪、输入屏蔽与死亡相机，随后由 GameMode 销毁旧 Pawn、选择 PlayerStart、生成并 Possess 新 Pawn，再通过 Reset GE 恢复属性；
6. **技能生命周期管理**：角色基础技能由 PlayerState 在初始化时授予一次；武器技能由 `UCombat` 在装备时授予，并通过 `FGameplayAbilitySpecHandle` 数组记录，在死亡清理旧武器时移除，避免重生后重复授予 Fire / Aim；
7. **战斗 UI 与动画**：包含准星、弹药计数和属性显示；动画侧包含 Aim Offset、原地转身、FABRIK 持枪 IK 与瞄准 FOV；UI 基础层正在向 Widget / WidgetController 分离的方向整理。

## 当前版本：FPS-v0.3.3（2026.12.08）

本版本的核心是 **ASC 归属迁移**，为死亡、重生和玩家长期状态建立正确的生命周期。详细记录见 [Docs/Changelog/FPS-v0.3.3.md](Docs/Changelog/FPS-v0.3.3.md)。

1. **ASC 归属迁移落地**：`AbilitySystemComponent` 与 `BaseAttributeSet` 从 `AGASCharacter` 迁到新建的 `AGASPlayerState`——`OwnerActor`（PlayerState）与 `AvatarActor`（Character）正式分离，能力、属性和冷却不再随 Pawn 销毁而消失。重生语义、跨死亡状态保留清单、授予点迁移与 AI 兼容等决策见 [Docs/Design/ADR-001-ASC-Ownership.md](Docs/Design/ADR-001-ASC-Ownership.md)；
2. **新增 `AGASPlayerState`**：持有 ASC（`Mixed` 复制模式）与 AttributeSet，`SetNetUpdateFrequency(100)`；`StartAbilities` 从 Character 迁至 PlayerState，由服务器在 PS 初始化时授予一次；
3. **`AGASCharacter` 只保留 ASC 转发**：删除角色自身的 ASC / AttributeSet / 能力授予逻辑，但继续实现 `IAbilitySystemInterface` 并转发到 PlayerState；新增 `InitAbilitySystemComponent()`，在服务器 `PossessedBy` 与客户端 `OnRep_PlayerState` 中执行 `InitAbilityActorInfo(PS, this)`；
4. **`UCombat` 统一 ASC 访问出口**：新增 `GetOwnerASC()`，Dash / Aim / Fire 的五个输入调用点统一走 `IAbilitySystemInterface`，不再假设 ASC 一定是 Character 的组件；
5. **★ 避免迁移后的静默失效**：ASC 迁到 PlayerState 后，`GetComponentByClass<UAbilitySystemComponent>()` 在 Character 上会返回 null，且不会主动报错；若继续沿用它，开火、瞄准和冲刺会静默失效，因此所有 ASC 读取必须走统一接口；
6. **武器能力改走装备事件**：`EquipWeapon` 根据 `WeaponData->AbilitiesToGrant` 授予能力；角色固有技能属于玩家身份，跟 PlayerState 生命周期走，武器技能属于装备，跟装备事件走；`GA_Dash_Base` 也改为从 ASC 获取 AttributeSet，不再依赖 Character 持有属性集；
7. **新增 / 更新资产**：新增 `BP_GASPlayerState` 并配置 StartAbilities；`BP_GASGamemodeBase` 的 PlayerStateClass 指向它；`W_PlayerStates` 随 ASC 迁移调整属性读取来源；同时纳入 `GASUserWidget` / `GASWidgetController` 基础类骨架；
8. **v0.3.3 的版本边界**：该标签只覆盖 ADR-001 的统一读取出口、新增 PlayerState、ASC 原子切换与客户端初始化时序；死亡检测、死亡表现和重生流程不属于该标签。发布时仍存在客户端 UI 属性读数异常，后续工作区已继续补 PlayerState 就绪通知与 UI 初始化流程。

历史版本说明见 [CHANGELOG.md](CHANGELOG.md)（索引）与 [Docs/Changelog/](Docs/Changelog/)（逐版本详情）。

## v0.3.3 之后的当前开发进展

以下改动已经存在于当前工作区，但**尚未单独创建新版本标签**：

1. **死亡检测与表现**：新增 `GA_Death`、`BP_GA_Death`、`GE_Death` 与 `Ability.Death` native tag；Health 归零后按 Tag 激活死亡能力，Character 监听 `State.Dead` 执行死亡表现，并只在 `NewCount > 0` 时进入死亡流程；
2. **完整重生链路**：Character 在服务器启动死亡计时，GameMode 负责 UnPossess / Destroy 旧 Pawn、移除死亡 GE、随机选择 `APlayerStart`、执行 `RestartPlayerAtPlayerStart`，随后检查新 Avatar、应用 `GE_ResetAttributeSet` 并恢复输入；
3. **武器技能清理与重建**：`UCombat` 将授予和移除拆成 `GrantWeaponAbilities` / `RemoveWeaponAbilities`，使用当前武器的 Handle 数组管理 Fire / Aim；`Spec.SourceObject` 记录来源武器，基础技能则继续保留在 PlayerState ASC 上；
4. **UI 初始化时序**：`AGASPlayerController` 在本地控制器的 `BeginPlay` / `OnRep_PlayerState` 中检测 PlayerState 就绪，通过一次性通知触发 HUD 初始化，避免客户端 BeginPlay 时过早读取空 PlayerState；
5. **命名与资产重定向**：修正 `GASUserWisget` → `GASUserWidget`、`GASGamemodeBase` → `GASGameModeBase` 以及死亡相机相关属性命名，并在 `DefaultEngine.ini` 中补充对应 CoreRedirects；
6. **当前实现边界**：武器技能 Handle 管理以“同一时间只有一把当前装备武器”为前提；死亡监听解绑、多客户端完整回归和更完整的 WidgetController 数据绑定仍应在后续版本中继续完善。

## 分支说明

| 分支 | 实现方式 | 定位 |
| --- | --- | --- |
| `main` | 蓝图主导：武器管理组件、动画蓝图、GAS 能力均在蓝图里搭建 | 日常开发主线 |
| **`cpp-dominant`** | **C++ 主导**：武器的挂载、可见性、Owner 驱动的复制时序全部在 C++ 层实现，蓝图只负责填数据 | 技术参考分支，不合并进 `main` |
| **版本分支（如 `v0.3.3`）** | 对应阶段的完整代码、资产与文档 | 版本开发与回溯 |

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
