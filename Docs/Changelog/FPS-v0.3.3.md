# FPS-v0.3.3（2026.12.08）

> **本版本范围**：ASC 归属迁移（ADR-001 落地顺序第 1–4 步）—— `AbilitySystemComponent` 与 `BaseAttributeSet` 从 `AGASCharacter` 迁到新建的 `AGASPlayerState`，`StartAbilities` 授予与 `EquipWeapon` 装备授予跑通。死亡检测、死亡表现、重生流程不在本版本；客户端 UI 属性读数异常为已知问题，留待下版本随 UI 重构解决。

## 源码

- **新增 `AGASPlayerState`**（`Player/PlayerState/GASPlayerState.h/.cpp`）：持有 ASC 与 `BaseAttributeSet`（均为默认子对象），ASC 复制模式 `Mixed`，`SetNetUpdateFrequency(100)`；实现 `IAbilitySystemInterface`（`GetAbilitySystemComponent` / `GetAttributeSet`）；`StartAbilities` 数组从 Character 迁来，`BeginPlay` 里 `HasAuthority` 下授予一次 —— PS 不随 pawn 销毁，spec 一直活在 ASC 上，重生不经过授予代码，因此无需判重（ADR-001 决策 3）。
- **`AGASCharacter` 剥离 ASC**（`GASCharacter.h/.cpp`）：删除 `AbilitySystemComponent` / `AttributeSet` / `StartAbilities` / `CurrentAbilities` / `GetAbilities` / `GrantAbilities`（`GetCurrentAbilities` / `GetStartAbilities` 一并注释）；保留 `IAbilitySystemInterface` 实现但改为转发到 `GetPlayerState<AGASPlayerState>()` —— 蓝图侧与 HUD 调用点零改动（ADR-001 决策 4）；新增 `InitAbilitySystemComponent()`，在 `PossessedBy`（服务器）与 `OnRep_PlayerState`（客户端，模拟代理的初始化也由这条覆盖）里执行 `ASC->InitAbilityActorInfo(PS, this)` —— `OwnerActor`（PS）与 `AvatarActor`（Character）正式分离；`BeginPlay` 里旧的模拟代理初始化随之删除。
- **`UCombat::GetOwnerASC()`**（`Combat.h/.cpp`）：ASC 访问的唯一出口，走 `IAbilitySystemInterface` 而不是 `GetOwner()->GetComponentByClass<UAbilitySystemComponent>()`；`Initiate_Dash` / `Initiate_Aim_Pressed` / `Initiate_Aim_Released` / `Initiate_Fire_Pressed` / `Initiate_Fire_Released` 共 5 处调用点全部切换。注意 `IAbilitySystemInterface` 的方法不是 `UFUNCTION`，引擎不生成 `Execute_GetAbilitySystemComponent` 静态转发，必须先在实例上 `Cast` 出接口指针再调用。
- **武器能力授予改走装备事件**（`Combat.cpp::EquipWeapon`）：装备时按 `WeaponData->AbilitiesToGrant` 授予（InputID 从 CDO 读取），不再随 `PossessedBy` 全量重授 —— 角色自带能力属「玩家身份」跟 PS 生命周期走，武器能力属「装备」跟装备 / 卸下事件走，避免重生时重复授予。
- **`GA_Dash_Base`**：`CanActivateAbility` 的体力检查与 `ActivateAbility` 取 `MaxWalkSpeed` 两处，从 `Cast<AGASCharacter>` 读成员改为 `ActorInfo->AbilitySystemComponent->GetSet<UBaseAttributeSet>()`；取不到属性集时 `CanActivateAbility` 返回 false、`ActivateAbility` 直接 `EndAbility`。

## 资产

- 新增：`Content/GAS/Player/State/BP_GASPlayerState`（配置 StartAbilities，含 `BP_GA_Dash` 等）。
- 更新：`BP_GASGamemodeBase`（PlayerStateClass 指向 `BP_GASPlayerState`）、`W_PlayerStates`（属性绑定随迁移改从 PlayerState 取 ASC —— 客户端有问题，见边界）。
- 新增文档：`Docs/Design/ADR-001-ASC-Ownership.md` —— 迁移的四个决策（重生语义 / 跨死亡状态保留清单 / 授予点迁移 / AI 兼容）、状态归属总表与验收标准。

## 本版本边界

- **★ `GetComponentByClass<UAbilitySystemComponent>()` 在迁移后静默返回 null**：ASC 一旦不在 Character 上，这条路查不到组件**且不报任何错** —— 开火 / 瞄准 / 冲刺全部静默失效，比编译错误难查得多。所有 ASC 读取必须走接口，不能假设宿主层级。
- **已知问题：客户端 UI 属性读数异常** —— `W_PlayerStates` 改从 PlayerState 取 ASC 后，客户端的 HUD 读数不工作。下个版本先修 UI：按「Widget（View）/ WidgetController（数据与事件通知）/ HUD（含 Model）」三层重构 UI 链路，UI 文件夹下将新增三个对应文件（此为教程雏形规划，后续可能调整）。
- ADR-001 落地顺序只完成第 1–4 步（统一读取出口 / 新增 PS / 原子切换 / 客户端时序）；因客户端 UI 未通，ADR 状态维持「已决策，未落码」，待 UI 修复与死亡重生完成后一并更新。
- **重生必须显式重置属性**：AttributeSet 留在 PS 上意味着死亡后 Health 保持 0 —— 重生流程若不用 Reset GE 重置，玩家会在出生点立刻再死一次（ADR-001 §5.3），做重生时是第一个要处理的坑。
- **下一步**：先修客户端 UI（三层重构），然后回到死亡检测（`Health <= 0` → `State.Dead` + 取消运行中能力）与重生流程（销毁旧 pawn → 计时 → 生成新 pawn → Reset GE → 重绑 HUD）。
