# ADR-001：AbilitySystemComponent 归属 PlayerState

> **状态**：已决策，未落码（v0.4.0 前置）
> **定位**：死亡 / 重生流程的架构前置。本 ADR 只定语义与边界，不含实现细节
> **关联代码**：`Source/FPS/Private/Character/GASCharacter.cpp:52-56`、`:249-295`、`:303-334`；`Source/FPS/Private/Component/Combat.cpp:51`；`Source/FPS/Private/AbilitySystem/GameplayAbilities/GA_Dash_Base.cpp:56-63`
> **关联文档**：`Docs/Design/Deferred-Decisions.md`、`Docs/Changelog/FPS-v0.3.1.md`

---

## 0. 一句话结论

把 `AbilitySystemComponent` 与 `BaseAttributeSet` 从 `AGASCharacter` 迁到新建的 `AGASPlayerState`，并让重生走「**销毁旧 pawn → 生成新 pawn**」。

**只有这条路径会真正执行 `SetAvatarActor` 与第二次 `InitAbilityActorInfo`**——即只有它能让 `OwnerActor`（State 宿主）与 `AvatarActor`（表现宿主）真正分离，也只有它能让属性、冷却、击杀数在角色重建后继续存在。

反过来说：**如果重生后一切重置，这次迁移的收益为零，不应该做。**

---

## 1. 背景

### 1.1 现状（v0.3.1 时点）

| 项 | 现状 | 位置 |
| --- | --- | --- |
| ASC 宿主 | Character 的默认子对象 | `GASCharacter.cpp:52-54` |
| AttributeSet | Character 的默认子对象（与 ASC 同 owner） | `GASCharacter.cpp:56` |
| 接口实现 | Character 实现 `IAbilitySystemInterface`，返回自己的 ASC | `GASCharacter.h:23` / `.cpp:298-301` |
| `AbilityActorInfo` 初始化 | 3 处，全部 `InitAbilityActorInfo(this, this)` | `.cpp:69-72`（模拟代理）、`:307-310`（服务器 PossessedBy）、`:325-328`（客户端 OnRep_PlayerState） |
| 能力授予 | `PossessedBy → GetAbilities() → GrantAbilities()` | `.cpp:249-295`、`:317-318` |
| 死亡处理 | 无。血量归零只是被钳到 0 | `BaseAttributeSet.cpp:105-125` |

### 1.2 为什么现在必须动

1. **伤害链路已通**（`GE_AmmoDamage` + SetByCaller），血量会真正归零，「死亡」从假设变成必须处理的状态。
2. **v0.3.1 已把「死亡 / 重生」列为下一步**（见 `Docs/Changelog/FPS-v0.3.1.md` 本版本边界）。
3. **ASC 在角色上时，死亡 = 状态全丢**：角色销毁 → 能力、属性、冷却、击杀数随 actor 一起消失，没有任何地方可以承载「跨死亡的状态」。

### 1.3 一个已有的隐含假设

`GA_Fire_Base.cpp:242` 的注释写着：

```
// Instigator = OwnerActor(PlayerState)，EffectCauser = AvatarActor(角色)
```

**代码链路本来就是按「OwnerActor 是 PlayerState」设计的，只是当前实现还没落实。** 本 ADR 本质上是把这个既有假设落成现实。

---

## 2. 四个决策

### 决策 1：重生语义 = 销毁旧 pawn + 生成新 pawn

- **决定**：死亡时销毁当前 Character，计时后在出生点生成一个**新的** Character 并 Possess。
- **理由**：这是唯一会走到 `ASC->SetAvatarActor(新角色)` 与二次 `InitAbilityActorInfo(PlayerState, 新Avatar)` 的路径，也就是唯一能证明 `OwnerActor ≠ AvatarActor` 确实成立的路径。
- **否决方案 A**：原地复活（保留同一个 Character）。
  - **否决理由**：`SetAvatarActor` 永远不会被调用，`AbilityActorInfo` 只初始化一次，「ASC 归属迁移」退化为纯粹的数据搬运，架构收益无法观测。
- **否决方案 B**：销毁 + 重生 + 全量重置。
  - **否决理由**：PS 上的状态与新建角色等价，被问「那为什么不把 ASC 放在 Character 上」时无法回答。

### 决策 2：跨死亡的状态保留清单

| 状态 | 宿主 | 重生后 | 成本 |
| --- | --- | --- | --- |
| Health / MaxHealth | PlayerState（AttributeSet） | **重置为满** | 0（原本就要做） |
| Stamina / MaxStamina | PlayerState（AttributeSet） | **重置为满** | 0 |
| WalkSpeed / DamageMultiplier | PlayerState（AttributeSet） | 保留（重置流程顺带归位） | 0 |
| 技能冷却（`GE_*Cooldown`） | PlayerState（GE 挂在 ASC 上） | **保留，继续计时** | **0 行**——迁移的直接产物 |
| 击杀数 `Kills` | PlayerState（复制字段） | **保留** | +15 行 |
| 武器 / 弹药 | Character（`UCombat` 持有） | 重置为满弹 | 0（默认行为） |
| 护甲 / 护盾 / 最大生命加成 | — | **本期不做** | 延期 |

- **理由**：保留项必须让「PS 上的状态」与「重建后的角色」产生可观测的差异，否则决策 1 白做。
- **冷却保留是零成本的证据点**：不需要额外代码，就能在演示中观察到「死前刚用过冲刺 → 复活后 CD 还在转」。
- **玩法后果（一并定死）**：冷却在死亡期间继续计时，即**死亡不能用来刷新冷却**。
- **延期项**：护甲 / 护盾 / 最大生命加成不在本期。但重置流程要用 GE 而不是直接 `SetHealth()`，将来加 MaxHealth 加成时不必改代码。

> ⚠️ **必须记住的坑**：「保留 AttributeSet」不等于「保留血量」。AttributeSet 留在 PS 上意味着 Health 数值也一起保留——死亡那一刻它就是 0。重生流程若不显式重置，**玩家会在出生点立刻再死一次**。见 §5.3。

### 决策 3：`StartAbilities` 迁至 PlayerState，授予点在 PS 生命周期

- **决定**：能力配置数组从 `AGASCharacter` 迁到 `AGASPlayerState`，在 PS 初始化时授予一次。武器能力改为跟「装备事件」（`EquipWeapon` / 卸下）走，不再跟 `PossessedBy` 全量重授。
- **理由**：
  1. **依赖方向**：PS 的 `BeginPlay` 发生在 pawn 生成之前（`PostLogin` → 创建 PS → 才 `RestartPlayer`）。若数组留在 Character，PS 就必须 `Cast<AGASCharacter>(GetPawn())` 去读「自己的」技能表——在自己身上读一个此刻还不存在的对象，形成「PS 依赖 Character」的反向耦合。
  2. **只需授一次**：PS 不销毁，能力 spec 一直活在 ASC 上，重生完全不经过授予代码，因此不需要重复授予判重。而 `PossessedBy` 每次重生都会执行，若授予点留在那里，判重逻辑就不可避免（当前 `GrantAbilities` 没有任何判重，重生必然导致技能重复授予）。
  3. **分层**：角色自带能力属于「玩家身份」，武器能力属于「装备」。ASC 持久之后，授予应当由**事件**（获得 / 失去武器）驱动，而不是由**生成**驱动。
- **否决方案**：数组保留在 Character，授予点退回 `PossessedBy`。
  - **否决理由**：可行，但把复杂度转移到了一处不该存在的地方——为「重复授予」写判重，而这个判重属于 PS 的职责。
- **后续扩展**：若将来引入多职业 / 多角色，改为 PS 持有的 `UPlayerAbilitySet` DataAsset（职业差异落在数据层），**授予点不变**。本期不抽 DataAsset，避免过度设计。

### 决策 4：AI 走同一接口，但 ASC 不在基类里写死来源

- **决定**：
  - `AGASPlayerState` 持有玩家的 ASC / AttributeSet，并实现 `IAbilitySystemInterface`。
  - `AGASCharacter` 删掉自己的 ASC / AttributeSet，**保留接口实现**，转发到 `PlayerState`。
  - 所有上层读取（`UCombat` 的 5 处、伤害 GE、Cue）统一走 `IAbilitySystemInterface`，不用 `GetComponentByClass<UAbilitySystemComponent>()`。
  - AI 敌人（无 PS）使用独立子类，自己创建 ASC 并覆盖 `GetAbilitySystemComponent()`。
- **理由**：`PlayerState` 只对「有玩家的单位」存在，AI 没有 PS。若在基类里写死「ASC 一定来自 PS」，第一个 AI 敌人就是空指针。
- **否决方案**：让所有单位都持有 PlayerState。
  - **否决理由**：与引擎语义冲突（PS 由 `GameMode`/`PlayerController` 驱动创建），是在跟框架对抗。
- **代价**：0 行额外代码——只是不把假设写进基类。但这条决定了「上层能不能零分支地支持两种 owner」。
- **保留接口转发的另一个作用**：蓝图侧 `GetAbilitySystemComponent(Character)` 一类节点、`W_PlayerStates` 的血量读数链全部零改动。**不做转发，破坏面会从 1 处涨到 4~5 处。**

---

## 3. 备选方案：ASC 应该放在哪

| 候选宿主 | 生命周期 | 复制到其他客户端 | 重生后可用 | 结论 |
| --- | --- | --- | --- | --- |
| `ACharacter` | 随 pawn 销毁 | ✅ | ❌ 全丢 | **否决**（现状，无法承载跨死亡状态） |
| `APlayerController` | 随玩家连接 | ❌ 不复制给其他客户端，服务器上也没有远程玩家的 PC | ⚠️ | **否决**（队友看不到属性/表现，且 AI 无 PC） |
| **`APlayerState`** | 随玩家会话，跨 pawn 重建 | ✅ | ✅ | **采用** |

`ASCReplicationMode` 维持 `Mixed`（`GASCharacter.h:105`）：OwnerActor = PlayerState，AvatarActor = Character，能力只复制给拥有者，属性与 Cue 复制给所有客户端——这正是 Mixed 的定义场景，不需要调整。

---

## 4. 状态归属总表

| 层 | 承载 | 典型内容 |
| --- | --- | --- |
| `AGASPlayerState` | 玩家身份 / 跨死亡状态 | ASC、AttributeSet、能力配置与授予、`Kills`、冷却 GE、`bIsDead` |
| `AGASCharacter` | 表现 / 控制 / 装备（随死亡重建） | 相机、手臂与网格、`UCombat`、武器实例、输入绑定、动画参数 |
| `AWeapon` / `UWeaponData` | 装备本身 | 弹药、挂点、武器能力列表、表现资源 |

---

## 5. 后果（Consequences）

### 5.1 必须接受的成本

| 成本 | 说明 |
| --- | --- |
| 初始化时序变复杂 | 3 处 `InitAbilityActorInfo` 全部改为 `(PlayerState, this)`，且客户端上 PS 与 pawn 的到达顺序不确定 |
| 重生要重调 ActorInfo | 新角色生成后必须 `SetAvatarActor` + 再次 `InitAbilityActorInfo` |
| PS 初始化时没有 pawn | 一切「授予 / 初始化」逻辑不能依赖 `GetPawn()` |
| HUD 绑定要改基准 | 现有 UI 从 pawn 取 ASC，需改为从 PS 取（或监听 possess 变化） |
| 多人联调矩阵变长 | Standalone / Listen Server + 1 Client / + 2 Client，三档都要过 |

### 5.2 必须一起做的配套改造

| 配套 | 原因 |
| --- | --- |
| `UCombat` 5 处直连改为走接口 | `GetOwner()->GetComponentByClass<UAbilitySystemComponent>()` 在迁移后**全部返回 null**，且**不报错**——开火 / 瞄准 / 冲刺会静默失效（`Combat.cpp:51/100/109/118/127`） |
| `GA_Dash_Base` 2 处改从 ASC 取 AttributeSet | 编译期就会报错（`:56-63`、`:125-126`），属于「先修掉」的机械改动 |
| 死亡时的能力取消 | `ActivationBlockedTags` 只拦**新激活**，不会掐掉正在运行的瞄准 / 开火。用 `GE_Death` 的「Cancel Abilities with Tag」声明式解决，代码里补一行 `CancelAbilities()` 兜底 |
| 武器能力授予点改为装备事件 | 否则重生时重复授予 |
| `InitAbilityActorInfo` 日志埋点 | 见 §8，这是「分离真的发生」的客观证据 |

### 5.3 属性重置（最容易漏的一步）

「保留 AttributeSet」的直接后果是 Health 在死亡后保持 0。重生流程必须包含：

```
重启流程 → 施加 Reset GE（Health = MaxHealth, Stamina = MaxStamina, WalkSpeed/DamageMultiplier 归位）
```

- 用 GE 而**不是**直接 `SetHealth()`：将来引入最大生命加成时，重置语义不用改代码。
- 重置顺序在「Possess 新角色之后」，避免 GE 落在没有 Avatar 的 ASC 上。
- 现有构造函数里的 `InitHealth(100)` 等默认值可以保留，但**「初始属性 = 默认值」这个假设在本期之后不再成立**，长期应迁为 InitialAttributes GE。

### 5.4 附带收益：击杀归属天然可得

迁移之后，GE 的 `EffectContext.Instigator` 直接就是**射手的 PlayerState**（因为能力宿主 OwnerActor 是 PS），不需要再从 Character 反查 `GetController()->GetPlayerState()`。

这意味着 `Kills` 的累加可以在受害者的 `PostGameplayEffectExecute` 里直接完成：

```
Health <= 0 → 从 Data.EffectSpec.GetContext() 取 Instigator → Cast<AGASPlayerState> → AddKill()
```

这条链路是 `GA_Fire_Base.cpp:242` 注释所预期的形态，迁移后自动成立。

---

## 6. 回看条件（什么时候这个决策会错）

| 条件 | 应重新评估的点 |
| --- | --- |
| 游戏不做重生，或重生后全量重置 | 整个迁移没有收益，回退为 ASC 在 Character |
| 对局完全由 AI 构成（无玩家） | PS 不参与，ASC 应回到 Character |
| 需要**跨关卡 / 跨会话**持久化 | `PlayerState` 不够，需要 GameInstance / SaveGame 承载，PS 只做会话内缓存 |
| AI 单位数量远超玩家 | 需要确认「两种 owner 共存」的成本是否被接受（当前判断：成本为 0，因上层走接口） |
| 出现无法收敛的初始化时序问题 | 退回「ASC 在 Character + 重生全量重置」，先保交付 |

---

## 7. 落地顺序（摘要）

| 步 | 内容 | 回滚 |
| --- | --- | --- |
| 0 | 本 ADR（语义封板） | — |
| 1 | 统一 ASC 读取出口（走接口，**无行为变化**） | ✅ |
| 2 | 新增 `AGASPlayerState`（只新增，不切换） | ✅ |
| 3 | 原子切换归属（唯一「编译 + 运行都可能炸」的提交） | ⚠️ 整步 |
| 4 | 补客户端时序（PS 与 pawn 到达顺序） | ✅ |
| 5 | 死亡检测（`Health <= 0` → `State.Dead` + 取消能力） | ✅ |
| 6 | 死亡表现 + 输入屏蔽 | ✅ |
| 7 | 重生（销毁 → 计时 → 生成 → 重置属性 → 重绑 HUD） | ✅ |
| 8 | 三人联调矩阵 + 文档 | — |

**排序原则**：先把调用点统一到接口（零风险），再新增（可单独回滚），最后只留一个提交真正切归属。**重构与新功能不混在同一个提交里。**

---

## 8. 验收：什么叫这条 ADR 被真正执行了

不是「能跑起来」，而是能拿出下面四条证据：

| # | 证据 | 观测方式 |
| --- | --- | --- |
| 1 | `OwnerActor` 与 `AvatarActor` 确实分离 | `InitAbilityActorInfo` 处打日志，死一次 / 复活一次应产生多行，且 Owner 恒为 PS、Avatar 随重生变化 |
| 2 | PS 上的状态跨死亡存活 | 死前用掉冲刺 → 复活后 CD 仍在转；`Kills` 不清零；Health 满 |
| 3 | 上层代码对 owner 无分支 | AI 敌人（ASC 在 Character）与玩家（ASC 在 PS）都能被同一个伤害 GE 命中 |
| 4 | HUD 绑定跟 ASC 而不是跟 pawn | 死亡 → 重生全过程血条不重建、不断绑、数值正确 |

---

## 9. 相关文档

- `Docs/Design/Deferred-Decisions.md` —— 延后决策登记（射线传输层 / 校验层 / 精度层）
- `Docs/Changelog/FPS-v0.3.1.md` —— 属性集与伤害链路，本 ADR 的直接前置
- `Docs/Notes/Cpp-Class-Structure.md` —— 类结构图，落地后需把 ASC / AttributeSet 从 `AGASCharacter` 挪到 `AGASPlayerState`
