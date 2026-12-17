# 元素射击核心战斗设计

> **状态**：设计基线，未落码  
> **日期**：2026.12.16  
> **当前项目基线**：FPS-v0.3.6  
> **定位**：春招作品集的多人联机元素射击核心战斗原型  
> **相关文档**：`Docs/Design/Fire-Shot-Chain-PlanA.md`、`Docs/Design/ADR-001-ASC-Ownership.md`、`Docs/Notes/GameplayTags.md`

---

## 0. 一句话概述

以现有 UE 5.9 + GAS 多人 FPS 为基础，实现雷、火、水三种武器元素及其两两反应，让角色、敌人和 `GA_SpawnBlock` 生成的特殊 Actor 共用一套服务器权威、数据驱动、可扩展的元素附着与反应框架。

本阶段追求的不是“完整波次生存游戏”，而是：

> **核心射击链路正确、三种元素反应可玩、敌人和障碍物能参与、双端表现一致、可以稳定演示。**

---

## 1. 范围与边界

### 1.1 本阶段目标

1. 保留并收尾现有射击、换弹、切枪、死亡重生链路。
2. 使用 `Element.Type.*` GameplayTag 表示元素身份。
3. 使用 C++ `UElementComponent` 统一支持武器、角色、敌人和特殊 Actor。
4. 实现雷、火、水单元素命中收益。
5. 实现雷火、雷水、水火三种反应。
6. 使用“无序元素对查表 + 反应策略对象”避免组合分支膨胀。
7. 支持 `GA_SpawnBlock` 生成的默认雷元素障碍物参与反应。
8. 保留至少一种真实敌人，使元素效果服务于实际战斗，而不是只能打靶。
9. 所有伤害、附着、反应和状态移除由服务器权威执行。
10. 最终提供可运行包、双人联机验证和可重复的元素演示场景。

### 1.2 明确移出本阶段

- 波次系统。
- 局外技能树与 SaveGame 成长。
- Roguelike 随机构筑。
- 第四种元素及更多组合。
- 多种敌人、Boss、多地图。
- Lag Compensation。
- 弹药客户端预测。
- 完整反作弊、匹配、大厅和账号系统。

### 1.3 Projectile 决策

当前开火链路为 HitScan，早期概述中的“发射实体子弹”尚未实现。

**春招核心版默认保留 HitScan**，元素通过命中上下文和 GameplayEffect Spec 传递。只有核心系统提前完成且回归稳定后，才考虑额外制作一把 Projectile 武器；不在元素系统落地期间重写全部武器弹道。

---

## 2. 玩法设计

### 2.1 武器与单元素效果

首版使用三把武器配置，不为元素系统额外扩张武器数量。

| 武器 | 元素 | 单元素命中收益 |
| --- | --- | --- |
| 全自动步枪 | `Element.Type.Lightning` | 命中有效战斗目标后，给射手施加移速增益 |
| 全自动步枪 | `Element.Type.Fire` | 命中有效战斗目标后，提高射手伤害修正系数 |
| 半自动手枪 | `Element.Type.Water` | 命中有效战斗目标后，按配置恢复射手已损生命值 |

规则：

1. 单元素收益通过各 `UElementDefinition` 配置的 GE 实现，不写进两两反应表。
2. 只有服务器确认的有效战斗目标触发收益；打墙、空射和无效命中不触发。
3. 默认攻击自己生成的障碍物不触发射手回血或增益，避免无成本刷取收益。
4. 移速、伤害倍率和生命值继续受现有 `MaxWalkSpeed`、`MaxDamageMultiplier`、`MaxHealth` 等属性约束。
5. 具体数值、持续时间、叠加规则全部资产配置，首版不在本文写死。

### 2.2 两两元素反应

| 组合 | 新组合形成时 `OnPairFormed` | 旧组合再次受击时 `OnElementHit` | 默认消耗建议 |
| --- | --- | --- | --- |
| 雷 + 火 | 以目标为中心造成小范围 AOE，并产生爆炸后的被迫位移；播放反应 Cue | 无 | 建议消耗雷、火附着，形成清晰触发节奏 |
| 雷 + 水 | 施加导电状态 GE，授予 `Element.State.Conductive` | 再次受到雷元素命中时，对周围敌人造成较低链式伤害，并受内部冷却限制 | 成对和链伤时均不默认消耗，由附着持续时间控制 |
| 水 + 火 | 施加易伤状态 GE，授予 `Element.State.ThermalShock` | 无专用 Action；后续水火伤害由伤害 `ExecCalc` 读取状态并提高结算倍率 | 不默认消耗，由附着持续时间控制 |

以上“消耗建议”是默认设计建议，最终由反应资产的 Consume Policy 配置决定，不在 `ElementComponent` 中写死。

### 2.3 雷水两阶段示例

```text
目标只有水附着
→ 第一次雷命中
→ 基础雷伤结算
→ 新增雷附着，形成雷水组合
→ 施加导电状态
→ 本次不触发链伤

目标已有雷水组合
→ 后续雷命中
→ 基础雷伤结算
→ 旧组合响应 OnElementHit
→ 冷却允许时触发一次链伤
→ 刷新本次雷附着，不重复创建导电状态
```

### 2.4 水火易伤示例

```text
目标只有水附着
→ 第一次火命中
→ 先按命中前的状态结算基础火伤
→ 新增火附着，形成水火组合
→ 施加水火易伤状态

后续水 / 火命中
→ ExecCalc 检测到目标易伤状态 + 伤害 Spec 携带水 / 火元素
→ 提高本次伤害
```

**首版默认新形成的水火易伤不反向放大“形成组合的这一发”**，避免结算顺序隐式改变伤害。

### 2.5 `GA_SpawnBlock` 障碍物

1. `GA_SpawnBlock` 只在服务器生成 Actor，客户端不各自生成权威副本。
2. 障碍物默认提供 / 携带 `Element.Type.Lightning`，这是生成物数据，不是能力身份标签。
3. 障碍物使用同一个 `UElementComponent`：
   - `ProvidedElements` 可包含雷；
   - 如果允许被攻击附着，`AttachedElements` 保存后续元素。
4. 障碍物至少支持“默认雷 + 外来火 → 雷火爆破”。
5. 若要求障碍物完整支持导电、易伤等 GE 状态，则其 Owner 必须提供可用 ASC；否则 Action 必须明确处理无 ASC 情况，不能静默假设所有目标都有 GE 容器。
6. 障碍物具有持续时间和销毁规则；销毁前清理其活跃反应与表现。

---

## 3. 核心架构

### 3.1 设计原则

> **组合由数据描述，行为由反应对象实现，Component 只负责附着状态、查表和流程派发。**

`UElementComponent` 中不得出现以下组合式逻辑：

```cpp
if (HasFire() && HasLightning()) { ... }
else if (HasWater() && HasLightning()) { ... }
else if (HasWater() && HasFire()) { ... }
```

必要的空指针、Authority、冷却和状态条件判断仍然保留；需要消除的是 Component 对每一种组合的硬编码认知。

### 3.2 数据流

```text
武器 / 障碍物 ProvidedElements
              │
              ▼
服务器确认命中与伤害目标
              │
              ├─ 基础伤害 GE（Spec 携带本次 Element.Type）
              │
              ▼
目标 UElementComponent::ReceiveElementHit
              │
              ├─ 读取旧附着，派发 OnElementHit
              ├─ 添加或刷新本次元素
              └─ 仅新增元素时派发 OnPairFormed
                          │
                          ▼
          UElementReactionDatabase 查无序元素对
                          │
                          ▼
            UElementReactionDefinition
                          │
                          ▼
          UElementReactionAction::Execute
             ├─ ApplyGameplayEffect
             ├─ Explosion
             └─ ChainLightning
```

### 3.3 类职责

| 类 | 职责 | 不负责 |
| --- | --- | --- |
| `UElementDefinition` | 单元素身份、附着参数、命中射手 GE、基础 Cue | 两两组合判断 |
| `UElementComponent` | 提供元素、附着、刷新、移除、复制、查表、派发、活跃反应清理 | 爆炸、链伤等具体玩法 |
| `FElementPair` | 提供顺序无关的组合 Key | 反应行为 |
| `UElementReactionDatabase` | 保存并查询组合定义 | 管理某个目标的附着生命周期 |
| `UElementReactionDefinition` | 配置两个触发阶段、命中元素、冷却、消耗和优先级 | 直接操作具体目标 |
| `UElementReactionAction` | 执行一个具体反应行为 | 决定目标当前有哪些元素 |
| `ExecCalc_Damage` | 读取伤害元素与目标状态，计算易伤等伤害修正 | 添加或移除元素附着 |

---

## 4. GameplayTag 规划

### 4.1 元素身份

在 `FPSTags.h/.cpp` 中使用 Native GameplayTag：

```text
Element.Type.Fire
Element.Type.Water
Element.Type.Lightning
```

这些标签只表示“是什么元素”，用于：

- `ProvidedElements` / `AttachedElements`。
- 伤害 Spec 的 `DynamicAssetTags`。
- 反应 Key。
- UI、Cue 与日志。

### 4.2 派生状态

```text
Element.State.Conductive
Element.State.ThermalShock
```

这些状态由 GE 授予，不参与元素对查表。不要把 `Element.State.*` 塞进 `Element.Type.*` 的附着列表。

### 4.3 表现标签

建议预留：

```text
GameplayCue.Element.Fire
GameplayCue.Element.Water
GameplayCue.Element.Lightning
GameplayCue.Element.Reaction.Explosion
GameplayCue.Element.Reaction.ChainLightning
GameplayCue.Element.Reaction.ThermalShock
```

标签字符串发布后不改名，避免破坏资产、存档和网络引用。

---

## 5. `UElementComponent` 数据模型

### 5.1 提供元素与附着元素分离

```cpp
// 我向外提供什么元素：武器子弹、障碍物效果
TArray<FGameplayTag> ProvidedElements;

// 我身上目前附着什么元素：角色、敌人、可附着障碍物
TArray<FAttachedElement> AttachedElements;
```

| Owner | ProvidedElements | AttachedElements |
| --- | --- | --- |
| 元素武器 | 当前武器元素 | 通常为空 |
| 玩家 / 敌人 | 通常为空 | 当前受到的元素附着 |
| 雷障碍物 | 默认雷 | 允许受击时保存外来附着 |

**只有目标的 AttachedElements 参与反应检测。** 武器记录雷元素不代表武器自己要执行雷火反应。

### 5.2 附着条目

不建议最终只使用 `TArray<FGameplayTag>`，因为它无法表达持续时间、来源和层数。

```cpp
USTRUCT(BlueprintType)
struct FAttachedElement
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    FGameplayTag ElementType;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    float RemainingDuration = 0.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    int32 Stacks = 1;

    // 后续需要击杀归属、来源免疫或清除特定来源时启用：
    // TWeakObjectPtr<AActor> SourceActor;
};
```

首版同元素重复命中的默认建议是“刷新持续时间，不增加层数”；`Stacks` 为后续扩展保留，不提前实现复杂叠层规则。

只有三种元素时，数组线性查找足够，不为查找性能提前引入复杂结构。

### 5.3 活跃反应状态

组件在服务器额外保存：

```cpp
TMap<FElementPair, FActiveReactionState> ActiveReactions;
```

`FActiveReactionState` 至少记录：

```cpp
FActiveGameplayEffectHandle StatusEffectHandle;
float NextAllowedHitTime = 0.f;
```

用途：

- 元素消失时移除对应的导电 / 易伤 GE。
- 限制全自动武器触发链伤的频率。
- 区分“组合已经形成”与“本次新形成组合”。
- 防止重复施加同一反应状态。

`ElementComponent` 是元素附着的唯一真相；ASC 上的 GE 只表达派生状态。两者不得各自运行一套互不通信的持续时间。

---

## 6. 无序元素对与反应数据库

### 6.1 `FElementPair`

雷 + 火与火 + 雷必须得到相同 Key：

```cpp
USTRUCT(BlueprintType)
struct FElementPair
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly)
    FGameplayTag A;

    UPROPERTY(EditDefaultsOnly)
    FGameplayTag B;

    bool operator==(const FElementPair& Other) const
    {
        return (A == Other.A && B == Other.B)
            || (A == Other.B && B == Other.A);
    }

    friend uint32 GetTypeHash(const FElementPair& Pair)
    {
        // 异或满足交换律，因此 A+B 与 B+A 的 Hash 相同
        return GetTypeHash(Pair.A) ^ GetTypeHash(Pair.B);
    }
};
```

无效 Tag 或 `A == B` 不构成两两反应，查询直接返回空。

### 6.2 数据库

```cpp
UCLASS(BlueprintType)
class FPS_API UElementReactionDatabase : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Element")
    TMap<FElementPair, TObjectPtr<UElementReactionDefinition>> Reactions;

    const UElementReactionDefinition* FindReaction(
        FGameplayTag First,
        FGameplayTag Second) const;
};
```

Component 只构造 Key 并查询，不知道“雷火”在玩法上意味着什么。

---

## 7. 反应定义与策略 Action

### 7.1 两个触发阶段

```cpp
UENUM(BlueprintType)
enum class EElementReactionTrigger : uint8
{
    OnPairFormed,
    OnElementHit
};
```

- `OnPairFormed`：新组合形成，例如爆炸、施加导电 / 易伤状态。
- `OnElementHit`：旧组合受到指定元素再次命中，例如雷水链伤。

### 7.2 反应上下文

`FElementReactionContext` 至少携带：

```text
SourceActor          攻击者或效果来源
TargetActor          被附着 / 被命中的 Actor
TargetElements       目标 ElementComponent
SourceASC            来源 ASC，可为空
TargetASC            目标 ASC，可为空
IncomingElement      本次命中的 Element.Type
Hit                  服务器确认后的命中信息
BaseDamage           本次基础伤害，供需要它的反应使用
ReactionDepth        二次反应深度，防止递归
```

Context 只传递本次结算所需数据，不让 Action 反查武器蓝图类或依赖某把具体武器。

### 7.3 Action 基类

```cpp
UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced)
class FPS_API UElementReactionAction : public UObject
{
    GENERATED_BODY()

public:
    virtual void Execute(const FElementReactionContext& Context);
};
```

Action 只在服务器执行。表现通过 GameplayCue 或复制状态到达客户端。

### 7.4 反应定义

```cpp
UCLASS(BlueprintType)
class FPS_API UElementReactionDefinition : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly)
    FElementPair Pair;

    UPROPERTY(EditDefaultsOnly, Instanced)
    TObjectPtr<UElementReactionAction> PairFormedAction;

    UPROPERTY(EditDefaultsOnly, Instanced)
    TObjectPtr<UElementReactionAction> ElementHitAction;

    UPROPERTY(EditDefaultsOnly)
    FGameplayTag RequiredHitElement;

    UPROPERTY(EditDefaultsOnly)
    float HitCooldown = 0.f;

    UPROPERTY(EditDefaultsOnly)
    bool bConsumeElementsOnPairFormed = false;

    // 为未来三元素同时附着预留：
    // int32 Priority = 0;
    // bool bExclusive = false;
};
```

---

## 8. 命中与反应结算顺序

### 8.1 开火收敛点

元素逻辑必须接入服务器统一命中漏斗；TargetData 重构后对应 `ResolveShot`，不能在 GA、武器、Projectile 和 GE 中各写一份。

基础规则继续遵守：

1. 伤害目标必须取服务器自己 trace 的结果。
2. 绝不使用客户端包中的 `HitActor` / `HitObjectHandle` 作为伤害对象。
3. 表现、扣弹、基础伤害和元素入口都收敛到同一结算路径。

### 8.2 首版结算顺序

```text
服务器确认命中
→ 从武器 ProvidedElements 读取本次元素
→ 构造 FElementReactionContext
→ 基础伤害 GE，Spec.DynamicAssetTags 添加本次元素
→ 目标 ElementComponent.ReceiveElementHit
     1. 保存 PreviousElements
     2. 旧组合响应 OnElementHit
     3. 添加或刷新 IncomingElement
     4. 仅真正新增元素时，检查并响应 OnPairFormed
→ 播放必要 Cue，复制附着状态
```

伪代码：

```cpp
void UElementComponent::ReceiveElementHit(
    const FElementReactionContext& Context)
{
    if (!GetOwner()->HasAuthority())
    {
        return;
    }

    const TArray<FGameplayTag> PreviousElements = GetAttachedElementTypes();

    DispatchElementHitActions(PreviousElements, Context);

    const bool bNewlyAttached = AttachOrRefreshElement(Context);

    if (bNewlyAttached)
    {
        DispatchPairFormedActions(PreviousElements, Context);
    }
}
```

执行 Action 前先收集本次需要处理的反应，避免某个爆炸 Action 消耗元素后，正在遍历的附着容器失效。

---

## 9. 三类反应的实现职责

### 9.1 通用 `UElementAction_ApplyGameplayEffect`

用于雷水、水火成对时的状态 GE：

- 从 Context 获取 SourceASC / TargetASC。
- 使用定义中配置的 EffectClass、Level 和 SetByCaller 数据。
- 将返回的 `FActiveGameplayEffectHandle` 写回目标活跃反应状态。
- 目标无 ASC 时按资产要求跳过或报告，不伪造成功。

### 9.2 `UElementAction_Explosion`

仅负责：

1. 以目标为中心进行范围查询。
2. 按配置筛选敌人，首版默认不伤害施法者、不启用友军伤害。
3. 对范围内有效目标施加爆炸 GE。
4. 对 `ACharacter` 执行服务器权威被迫位移，例如 `LaunchCharacter`。
5. 播放爆炸 GameplayCue。
6. 根据 Consume Policy 消耗雷、火附着。

范围、伤害、位移强度全部由资产或 SetByCaller 配置。

### 9.3 `UElementAction_ChainLightning`

仅负责：

1. 验证本次 IncomingElement 是雷。
2. 验证目标具有有效雷水组合且服务器冷却已就绪。
3. 查询周围候选敌人。
4. 按距离、最大目标数或跳数筛选。
5. 对链节目标施加较低伤害 GE。
6. 为每个链节播放 GameplayCue。
7. 写入下一次允许触发时间。

首版链伤不追求复杂“从上一个目标继续寻找最近目标”的多跳寻路；可以先实现以主目标为中心的一次范围链伤，再按演示效果扩展。

### 9.4 水火易伤与 `ExecCalc_Damage`

开火时为伤害 Spec 添加元素：

```cpp
SpecHandle.Data->DynamicAssetTags.AddTag(IncomingElement);
```

`ExecCalc_Damage` 读取：

```cpp
const bool bHasVulnerability =
    TargetASC->HasMatchingGameplayTag(
        FPSTags::Element_State_ThermalShock.GetTag());

const bool bIsFireOrWater =
    EffectSpec.DynamicAssetTags.HasAny(FireAndWaterTags);

if (bHasVulnerability && bIsFireOrWater)
{
    Damage *= VulnerabilityMultiplier;
}
```

这里的条件属于伤害公式，不是组合分发分支，可以接受。

---

## 10. 联机、ASC 与生命周期

### 10.1 服务器权威

以下操作只在服务器执行：

- 添加、刷新和移除附着。
- 判断组合是否形成。
- 执行爆炸、链伤和位移。
- 施加或移除状态 GE。
- 写入反应内部冷却。
- 清理死亡和销毁状态。

客户端不得各自检测并结算一次反应。

### 10.2 客户端表现

1. `AttachedElements` 通过组件复制或等效复制结构同步，供 HUD 使用。
2. 数值和派生状态通过 ASC / GE 正常复制。
3. 爆炸、链伤和元素附着表现通过 GameplayCue 播放。
4. 不为了表现额外编写一套客户端反应伤害逻辑。

### 10.3 玩家与 AI 的 ASC 来源

- 玩家：ASC 位于 `AGASPlayerState`，Character 通过 `IAbilitySystemInterface` 转发。
- AI：按 ADR-001 使用自己的 ASC 与接口实现。
- 上层统一通过接口获取 ASC，不用 `GetComponentByClass<UAbilitySystemComponent>()` 假设 ASC 一定在 Pawn 上。
- 特殊 Actor：只有需要接收 GE 时才提供 ASC；Component 和 Action 必须允许 TargetASC 为空并作出明确处理。

### 10.4 死亡与重生清理

玩家 ASC 在 PlayerState 上，旧 Pawn 销毁后 ASC 仍存在。因此：

> **旧 Pawn 销毁前必须显式移除元素派生的持续 GE，不能只依赖 ElementComponent 随 Pawn 销毁。**

死亡 / 重生流程需要：

1. 调用 `ClearAllElementsAndReactions`。
2. 移除 ActiveReactions 中所有状态 GE Handle。
3. 清除附着、反应冷却和未完成的表现。
4. 确保新 Pawn 不继承旧身体的导电、易伤或元素附着。

---

## 11. 边界规则

### 11.1 同元素重复命中

- 不触发两两反应。
- 默认刷新附着时间。
- 不重复创建相同派生状态 GE。
- 单元素命中收益是否每发触发，由元素定义和数值冷却控制。

### 11.2 三种元素同时附着

首版建议限制最多两种不同元素，第三种进入时使用明确替换规则；推荐默认替换最早附着的元素。

如果后续允许三种共存，则通过 `Priority` / `bExclusive` 决定一次命中触发多个反应还是只触发最高优先级反应，不添加组合特判。

### 11.3 元素到期

移除任意元素时：

1. 找出包含该元素的活跃组合。
2. 移除对应状态 GE。
3. 清除内部冷却和活跃记录。
4. 播放必要的结束 Cue。
5. 再移除附着条目并通知客户端。

### 11.4 防止递归

反应造成的二次伤害默认：

- 不再附着元素。
- 不再触发新反应。
- 或携带 `ReactionDepth = 1`，超过限制直接停止反应派发。

不得出现“雷伤 → 链伤 → 链伤再次挂雷 → 再次链伤”的无限递归。

### 11.5 高频命中

- 雷水链伤必须有内部冷却。
- 冷却使用服务器时间，不依赖客户端 Timer。
- 雷火若允许不消耗元素，也必须通过“仅新组合形成”或独立冷却防止每发爆炸。

---

## 12. UI 与表现

### 12.1 最小 UI

- 目标或本地玩家当前附着元素图标。
- 导电、易伤状态图标。
- 可选：附着剩余时间环。
- 演示阶段保留可关闭的伤害数值与反应日志，便于验证倍率和冷却。

### 12.2 最小 Cue

- 单元素命中：雷、火、水各一种可区分反馈。
- 雷火：爆炸与位移反馈。
- 雷水：主目标到链节目标的连线或电弧。
- 水火：易伤状态形成与结束反馈。

表现不得反向成为权威状态来源；Cue 丢失不能改变伤害和附着结果。

---

## 13. 展示场景

波次系统取消后，使用一张手工布置的小地图和一键重置功能形成可重复演示。

### 区域一：水火易伤

- 一个高血量敌人。
- 展示形成易伤前后的伤害差异。
- 验证只有水 / 火伤害获得对应倍率。

### 区域二：雷水链伤

- 三到四个距离较近的敌人。
- 先形成雷水状态，再用雷枪触发链伤。
- 能清楚区分主目标伤害与链节伤害。

### 区域三：雷火与障碍物

- 玩家生成默认雷障碍物。
- 用火枪触发爆炸和位移。
- 证明特殊 Actor 与角色共用同一反应框架。

展示场景中的敌人应会移动或反击，避免整个系统退化为静态打靶。

---

## 14. 验证清单

### 14.1 逻辑测试

- [ ] 雷 + 火与火 + 雷查询到同一个定义。
- [ ] 同元素重复命中只刷新，不触发组合。
- [ ] 第一次雷命中水目标只形成状态，不立即链伤。
- [ ] 后续雷命中才触发链伤。
- [ ] 水或其他非指定元素不会误触发雷水 `ElementHitAction`。
- [ ] 高频雷命中受链伤冷却限制。
- [ ] 雷火只在新组合形成时爆炸一次。
- [ ] 新形成的水火易伤不放大形成组合的这一发。
- [ ] 后续水火命中正确获得易伤倍率，雷伤不误吃倍率。
- [ ] 任一组成元素到期后，派生状态 GE 同步移除。
- [ ] 链伤和爆炸不会造成无限递归。
- [ ] 障碍物默认雷 + 火能够正确爆炸。
- [ ] 玩家死亡重生后不保留旧元素状态。

### 14.2 联机测试

- [ ] Listen Server 主机与远程客户端结果一致。
- [ ] 只有服务器修改伤害、附着、位移和冷却。
- [ ] 客户端不重复触发爆炸或链伤。
- [ ] 客户端能看到附着状态、易伤 / 导电状态和反应 Cue。
- [ ] 延迟与丢包模拟下，不发生同一反应多次权威结算。
- [ ] 服务器不使用客户端上报的 HitActor 作为伤害目标。
- [ ] 障碍物在双端只生成一个权威实例。

---

## 15. 推荐文件划分

```text
Source/FPS/Public/Element/
├── ElementComponent.h
├── ElementTypes.h
├── ElementDefinition.h
├── ElementReactionDefinition.h
├── ElementReactionDatabase.h
└── Actions/
    ├── ElementReactionAction.h
    ├── ElementAction_ApplyEffect.h
    ├── ElementAction_Explosion.h
    └── ElementAction_ChainLightning.h
```

对应实现放在 `Source/FPS/Private/Element/`。

资产建议：

```text
Content/GAS/Elements/
├── Definitions/
│   ├── DA_Element_Fire
│   ├── DA_Element_Water
│   └── DA_Element_Lightning
├── Reactions/
│   ├── DA_Reaction_FireLightning
│   ├── DA_Reaction_WaterLightning
│   ├── DA_Reaction_WaterFire
│   └── DA_ElementReactionDatabase
├── Effects/
└── Cues/
```

---

## 16. 落地顺序

### 阶段一：前置收尾

- 耐力回复与基础补给。
- TargetData 规范化。
- 服务器命中与基础伤害校验。
- 确认统一开火结算入口。

### 阶段二：单元素与组件

- Native Element Tags。
- `UElementDefinition`。
- `UElementComponent` 提供 / 附着模型。
- 附着刷新、移除与复制。
- 三种单元素命中收益。

### 阶段三：反应框架

- `FElementPair` 与数据库。
- ReactionDefinition / Action / Context。
- 通用 ApplyEffect Action。
- 活跃反应状态和到期清理。

### 阶段四：三种反应

- 雷火 Explosion。
- 雷水导电与 ChainLightning。
- 水火状态与 ExecCalc 易伤。
- Cue、HUD 和反应日志。

### 阶段五：特殊 Actor 与实战

- `GA_SpawnBlock` 接入。
- 敌人 ASC、受击、死亡、射击和回血。
- 三个演示区域与一键重置。

### 阶段六：回归与交付

- 双人 PIE、延迟和丢包测试。
- 死亡重生、切枪换弹和元素组合交叉回归。
- 打包、演示视频、截图、README 和面试材料。

---

## 17. 完成定义

只有同时满足以下条件，才能称为“元素射击核心版完成”：

1. 三把武器能稳定造成对应元素伤害和单元素收益。
2. 三种反应均可通过真实射击触发，而不是调试按钮直接调用。
3. 雷水的两阶段和水火的伤害倍率顺序符合本文。
4. 角色、敌人和默认雷障碍物共用 Component，没有三套附着逻辑。
5. 新增反应不需要修改 Component 的组合分支。
6. 附着到期、死亡、障碍物销毁都不会遗留状态 GE。
7. 主机与客户端不重复结算，表现和权威状态一致。
8. 至少一组真实敌人能够参与所有演示。
9. 项目可打包运行，演示流程可一键重置并稳定重复。
10. README 只声明已经实际实现和验证的内容，波次与技能树明确列为后续方向。
