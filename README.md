# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.9** + **GameplayAbilitySystem** 的第一人称射击项目，作为学习与作品集项目维护。

## 当前版本：FPS-v0.3.3（2026.12.08）

本版本说明（详细记录见 [Docs/Changelog/FPS-v0.3.3.md](Docs/Changelog/FPS-v0.3.3.md)）：

1. **ASC 归属迁移落地**：`AbilitySystemComponent` 与 `BaseAttributeSet` 从 `AGASCharacter` 迁到新建的 `AGASPlayerState` —— `OwnerActor`（PlayerState）与 `AvatarActor`（Character）正式分离，能力、属性、冷却不再随 pawn 销毁而消失。这是死亡 / 重生流程的架构前置（即 v0.3.2 留下的「下一步」），四个决策（重生语义 / 跨死亡状态保留清单 / 授予点迁移 / AI 兼容）的完整论证见新增文档 [Docs/Design/ADR-001-ASC-Ownership.md](Docs/Design/ADR-001-ASC-Ownership.md)；
2. **`AGASPlayerState`**：持有 ASC（`Mixed` 复制模式）与 AttributeSet，`SetNetUpdateFrequency(100)`；`StartAbilities` 从 Character 迁来，`BeginPlay` 时由服务器授予一次 —— PS 不随 pawn 销毁，spec 一直活在 ASC 上，重生不经过授予代码，因此无需判重；
3. **`AGASCharacter` 只留转发**：删掉自身的 ASC / AttributeSet / `StartAbilities` / `GetAbilities` / `GrantAbilities`，但保留 `IAbilitySystemInterface` 实现并转发到 PlayerState —— 蓝图侧与 HUD 的读数链零改动；新增 `InitAbilitySystemComponent()`，在 `PossessedBy`（服务器）与 `OnRep_PlayerState`（客户端，同时覆盖模拟代理）里执行 `InitAbilityActorInfo(PS, this)`；
4. **`UCombat` 统一 ASC 出口**：新增 `GetOwnerASC()`，走 `IAbilitySystemInterface` 而不是 `GetComponentByClass<UAbilitySystemComponent>()`；Dash / Aim / Fire 共 5 处调用点全部切换。注意该接口的方法不是 `UFUNCTION`，引擎不生成 `Execute_` 静态转发，必须先在实例上 `Cast` 出接口指针再调用；
5. **★ `GetComponentByClass<UAbilitySystemComponent>()` 在迁移后静默返回 null**：ASC 一旦不在 Character 上，这条路查不到组件**且不报任何错** —— 开火 / 瞄准 / 冲刺全部静默失效，比编译错误难查得多。所有 ASC 读取必须走接口，不能假设宿主层级；
6. **武器能力授予改走装备事件**：`EquipWeapon` 里按 `WeaponData->AbilitiesToGrant` 授予 —— 角色自带能力属「玩家身份」跟 PS 生命周期走，武器能力属「装备」跟装备 / 卸下事件走，不再随 `PossessedBy` 全量重授（避免重生时重复授予）；`GA_Dash_Base` 两处改为从 ASC `GetSet<UBaseAttributeSet>()` 取属性集，不再 Cast 角色读成员；
7. **新增 / 更新资产**：新增 `BP_GASPlayerState`（配置 StartAbilities）；`BP_GASGamemodeBase` 的 PlayerStateClass 指向它；`W_PlayerStates` 属性绑定随迁移改从 PlayerState 取 ASC；
8. **已知问题**：迁移后**客户端 UI 属性读数异常**（HUD 从 PlayerState 取 ASC 的链路在客户端不工作），本版本不处理，下个版本随 UI 重构一并解决；
9. **下一步**：先修客户端 UI —— 按「Widget（View）/ WidgetController（数据与事件通知）/ HUD（含 Model）」三层重构 UI 链路，UI 文件夹下将新增三个对应文件（此为教程雏形规划，后续可能调整）；之后回到死亡检测（`Health <= 0` → `State.Dead` + 取消运行中能力）与重生流程（销毁旧 pawn → 计时 → 生成新 pawn → Reset GE → 重绑 HUD）。**必须记住**：AttributeSet 留在 PS 上意味着死亡后 Health 保持 0 —— 重生流程若不显式用 Reset GE 重置属性，玩家会在出生点立刻再死一次（ADR §5.3）。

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

- Unreal Engine 5.9（C++ 与蓝图混合开发）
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
