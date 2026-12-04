# 开火链路重构：方案 A 预览（每发一个 `WaitTargetData`）

> **状态**：设计预览，未落码
> **定位**：实习作品集项目的**推荐落地方案**——比方案 C 少一半代码，且是 GAS 的标准做法
> **前置**：C 方案预览见 `Docs/Design/Fire-Shot-Chain-PlanC.md`（保留作为"我知道更进一步的形态"的对照）
> **关联代码**：`Source/FPS/Private/AbilitySystem/GameplayAbilities/Fire/GA_Fire_Base.cpp:131`、`Source/FPS/Private/Weapon/Weapon.cpp:116`

---

## 0. 一句话结论

用 GAS 自带的 `UAbilityTask_WaitTargetData` + `AGameplayAbilityTargetActor_SingleLineTrace`，**一发一个 Task**：客户端在本机相机上打射线、把 `FHitResult`（含终点）上报，服务器只消费结果。

**为什么这个项目该用 A 而不是 C**：C 的手搓传输层（约 40 行 + 两个坑）在这里换不到任何可演示的收益；A 用 3 行 factory + 1 个回调就得到同样的语义，而且是面试官一眼能认出来的写法。

---

## 1. 为什么 A 治首发偏治得更彻底

`AGameplayAbilityTargetActor_Trace::AimWithPlayerController` 干的是**三段式取景**（`GameplayAbilityTargetActor_Trace.cpp:83-131`）：

1. `PC->GetPlayerViewPoint` 拿**本机相机**的 POV；
2. 从相机打一条射线，找出**准星实际指向的那个点**（并按 `MaxRange` 球体裁剪）；
3. 把射线方向改成「从 `StartLocation`（枪口/眼位）→ 那个点」，最终 trace 是 `TraceStart + dir * MaxRange`。

这带来两个我们现在没有的东西：

| | 现在的 `WeaponTrace` | TargetActor |
| --- | --- | --- |
| 射线起点 | 相机原点 | **枪口/角色眼位**（`StartLocation`） |
| 射线方向 | 相机朝向 | **指向准星的命中点** |
| 谁产生数据 | 本机客户端 | 本机客户端（同一台机器） |

也就是说 A 顺便把「弹线从枪口出发、但打向你瞄的地方」这件事做对了——这是 FPS 的标准模型，而现在的代码是从相机原点打，所以弹线看起来像从眼睛出来。

**而首发偏的根因被结构性消除**：数据在**本机**产生（客户端或监听主机），服务器从不重建客户端的取景。并且 `ShouldSpawnTargetActor()` 在专用服务器上对远程客户端返回 false（`AbilityTask_WaitTargetData.cpp:120-135`），**服务器连 TargetActor 都不会 spawn**，那条"退化到眼位"的分支根本不存在。

---

## 2. 数据流

```text
客户端（本机）——每发一个 Task，全程同步完成
  FireOnce()
    └─ WaitTargetData(Instant, TargetActorClass) → ReadyForActivation()
          ├─ Spawn TargetActor → StartTargeting → ConfirmTargeting()
          │     └─ PerformTrace：相机取景 → 从枪口朝准星命中点打一条线扫
          ├─ OnTargetDataReadyCallback：开预测窗口 → CallServerSetReplicatedTargetData
          └─ ValidData.Broadcast(Data)        ← 客户端自己先拿到结果

服务器（对远程客户端）——⚠️ 不建 Task，ActivateAbility 里手动绑一次
  ActivateAbility → 绑 AbilityTargetDataSetDelegate + 补刷缓存（一次，覆盖整轮连发）
  OnShotDataReplicated(Data)                 ← 每来一发触发一次
          ├─ PlayThirdPersonPresentationLayer(Cue 多播)
          └─ CurrentWeapon->ConsumeAmmo()
```

**关键**：客户端和服务器**共用一个处理函数**（`OnShotDataReady` / `OnShotDataReplicated` 里的判定逻辑相同），差别只在"数据从哪来"——客户端是自己 trace 出来的，服务器是收上来的。数据源相同，所以不会再出现基准不同。

⚠️ **服务器侧不能靠"每发一个 `WaitTargetData` Task"来等数据**，理由见 §4.4。服务器必须手动绑一次委托。

---

## 3. 改动清单

| 文件 | 函数 / 成员 | 动作 |
| --- | --- | --- |
| `GA_Fire_Base.h` | `TSubclassOf<AGameplayAbilityTargetActor> FireTargetActorClass` | 新增（`EditDefaultsOnly`，指 BP 里配好的 TargetActor） |
| 同上 | `OnShotDataReady(const FGameplayAbilityTargetDataHandle&)` | 新增，`UFUNCTION()` 绑 `ValidData` |
| 同上 | `FireOnce()` | 改为「起一个 Task」，不再自己打射线 |
| 同上 | `PlayFirstPersonPresentationLayer` / `PlayThirdPersonPresentationLayer` | **保留**，只是调用点从 `FireOnce` 挪到 `OnShotDataReady` |
| `GA_Fire_Base.cpp` | `FireOnce` | 空弹判定 + `WaitTargetData` + `ReadyForActivation` |
| 同上 | `OnShotDataReady` | 权威端 → Cue + 扣弹；客户端 → FP 表现 |
| `GA_Fire_Base.cpp` | `ActivateAbility` | **权威端手动绑一次委托**（`AbilityTargetDataSetDelegate(SpecHandle, ActivationPredictionKey)` + `CallReplicatedTargetDataDelegatesIfSet`）+ 存 `FDelegateHandle`；**不再调 `StartFire()`**（否则服务器会自己再打一发） |
| `GA_Fire_Base.cpp` | `EndAbility` | **解绑** `ShotDataDelegateHandle`（`InstancedPerActor` 复用实例，不解绑下一次激活会重复绑 → 双倍扣弹） |
| `GA_Fire_Base.h` | `FDelegateHandle ShotDataDelegateHandle` | 新增 |
| `Weapon.h/.cpp` | `ServerWeaponStartViewPoint` / `ClientViewLocation` / `ClientViewDirection` | **删**（不再需要任何视点上报） |
| `Weapon.h/.cpp` | `WeaponTrace` | **保留但从开火链路上摘掉**；C4 阶段的验证射线还可以复用它 |
| `GA_FullAuto.cpp` | `StartFire` | 定时器只在「本机」挂（`!HasAuthority \|\| IsLocallyControlled`） |
| 资产 | `AGameplayAbilityTargetActor_SingleLineTrace` 的 BP 子类 | **新建**，配 `TraceProfile` / `StartLocation` / `MaxRange` |
| 资产 | 碰撞配置（Project Settings → Collision） | **新建** 一个 Profile 代替代码里的 `ECC_Weapon` + ResponseParams |

代码量估计：**净减**。删掉视点上报（约 25 行）+ `FireOnce` 的双端分支（约 30 行），加回 Task 起停（约 10 行）和一个回调（约 25 行）。

---

## 4. 四个隐性成本（A 真正要付的代价）

### 4.1 碰撞配置从代码搬到资产，且**线扫没有半径**

`AGameplayAbilityTargetActor_Trace` 用的是 `FCollisionProfileName TraceProfile`（`GameplayAbilityTargetActor_Trace.h:48-49`），走 `LineTraceMultiByProfile`。而现在 `AWeapon::WeaponTrace` 是 `SweepSingleByChannel(ECC_Weapon)` + 自定义 `ResponseParams` + `TraceRadius` **球扫**。

- **通道/响应**：可以在 Project Settings 里建一个 Profile 复刻，甚至比现在散在代码里的 `ResponseParams` 更干净（这是收益）。
- **半径**：**丢了**。球扫的"擦边也能中"的手感会没，命中判定变硬。

补回来的成本很低——基类给了现成的静态函数 `SweepWithFilter`（`GameplayAbilityTargetActor_Trace.h:33`）。写一个约 25 行的子类 override `PerformTrace`，把 `LineTraceWithFilter` 换成 `SweepWithFilter(MakeSphere(TraceRadius))` 即可。**这是这个方案里最值得花的一小时**，也正好是能写进简历的一句话。

### 4.2 `StartLocation` 默认在世界原点
`FGameplayAbilityTargetingLocationInfo` 默认 `LocationType = LiteralTransform` 且 `LiteralTransform` 是单位变换（`GameplayAbilityTargetTypes.h:316-373`）。不显式配置的话，`PerformTrace` 的 `TraceStart` 就是 **(0,0,0)**，方向计算全错。必须在 TargetActor 的 BP 默认值里把它设成枪口 socket 或角色眼位。

**顺带一个手感问题**：起点放在枪口，意味着贴墙时射线从墙体内部出发 → 打空或打到墙背面。这也是为什么很多射击游戏把 `StartLocation` 取在**眼位**而不是枪口，或者先做一次"枪口是否可用"的检查再回退到眼位。建议这一步就配成眼位，省下后面调试。

### 4.3 每发 Spawn/Destroy 一个 Actor
10 发/秒 = 每秒 10 次 `SpawnActorDeferred` + `Destroy`，且 `bDestroyOnConfirmation` 默认 true（`GameplayAbilityTargetActor.cpp:23`）。在这个体量下可以忽略，但**面试时可以主动讲**：这是 A 的唯一实质代价，C 方案就是为了消掉它。

### 4.4 ⚠️ 多个并发 Task 会共享同一个委托 → N 倍消费

**这是 A 用在全自动上唯一的致命点，必须绕开。**

`AbilityTargetDataSetDelegate` 的索引是 `(SpecHandle, ActivationPredictionKey)`（`AbilitySystemComponent_Abilities.cpp:4145-4148`），而这两个值在**一次激活内是恒定的**。所以每个 `WaitTargetData` Task 在服务器上 `RegisterTargetDataCallbacks` 时，都是往**同一个 multicast** 上 `AddUObject`（`AbilityTask_WaitTargetData.cpp:207-214`）。

后果：

| 服务器上的状态 | 一发数据到达时 |
| --- | --- |
| 只有 1 个 Task 在等 | 正常消费 1 次 ✅ |
| 有 N 个 Task 在等（服务器也调了 `FireOnce`） | **N 个回调全部触发 → 扣 N 发弹、播 N 次 Cue** ❌ |
| 一个 Task 都没建（服务器不调 `FireOnce`） | **没人消费，数据进单槽缓存后被下一发覆盖** ❌ |

而全自动 10 发/秒 + RTT 100ms 以上，就**必然**出现"多发在途"。所以服务器侧只能走法外一条路：

> **服务器不建 Task，在 `ActivateAbility` 里手动绑一次委托，每来一发就地消费。**

这段代码其实就是 C 方案的服务器侧，约 10 行 + 一个 `FDelegateHandle`。**A 与 C 的差别因此精确地收敛成了"客户端怎么产生数据"这一件事。**

半自动不受此影响（一次激活 = 一发，Task 天然只有一个），所以 A 对半自动是完美契合的；这也意味着**全自动那条链路必须用"手动绑定"的写法**——写的时候别用 Task 省事。

---

## 5. 停手线（明确不做）

这一节比上面任何一节都重要。**这个项目的目标是理解双端流程，不是做一个能上线的射击游戏。**

| 项 | 决定 | 理由 |
| --- | --- | --- |
| 弹药预测 + seq/ack | **不做**。留 `// TODO: 弹药预测见 Docs/Design/...` | 没有换弹系统之前，它保护的"末发闪一下"根本不会出现 |
| 服务器验证射线（遮挡/锥角） | **只做射速间隔校验**（5 行），其余留 TODO | 没有伤害结算之前，验不验都没有可观测后果 |
| 自定义 TargetData 携带 seq | **不做** | 同 1 |
| 表现分层（枪口/弹孔分离） | **不做** | 视觉细节，与"双端流程"这个学习目标无关 |
| 首发偏的完整复现与量化 | **做过了，写进文档就够了** | 你已经踩到了，并且知道了机理 |

---

## 6. 面试怎么讲（三段，每段 20 秒）

> **一、双端流程**
> "开火是 LocalPredicted 能力，两端都激活。客户端在 `FireOnce` 里起一个 `WaitTargetData`，用本机相机打射线得到一个 `FHitResult`；GAS 会通过 `ServerSetReplicatedTargetData` 把它可靠地送到服务器，服务器只消费这个结果去打 Cue 和扣弹。所以命中判定是客户端产生的，服务器不重算。"

> **二、踩过的坑**
> "最早我自己写了个 RPC 上报视点和方向，结果每轮连发的**第一发**打偏。查下来是两个原因：一是初始版本服务器自己挂定时器、自己打枪，和客户端的定时器相位不同步；二是首发的视点上报 RPC 挂在武器 Actor 上，和能力的激活 RPC 不在同一条通道，**跨通道无序**，所以第一发必然用不到视点、退化成服务器眼位。而 `WaitTargetData` 的数据本来就是挂在 ASC 的预测键通道上、还带缓存兜底，这两个问题它天然没有——所以最后换成了它。"
>
> （这段是整个作品集里最值钱的部分：**它证明你会查引擎源码，而不是只会拼节点。**）

> **三、取舍**
> "WaitTargetData 每个 Instant 确认都会 spawn 一个 TargetActor，高射速下是持续开销；更省的写法是自己在 C++ 里打射线、构造 `FGameplayAbilityTargetData_SingleTargetHit` 直接调 `CallServerSetReplicatedTargetData`，省掉 Actor。我按学习目标选了前者，把后者写进了 docs。"

---

## 7. A 会不会白做？（不会）

A 和 C 的**服务器侧代码是同一份**（按 §4.4，服务器本来就必须手动绑委托），差别全在客户端的数据产生方式：

| | A | C |
| --- | --- | --- |
| 客户端数据产生 | TargetActor 的 `PerformTrace` | 自己的 `WeaponTrace` |
| 客户端上线方式 | Task 自动（含预测窗口与打包） | 手写 `FScopedPredictionWindow` + `CallServerSetReplicatedTargetData` |
| 服务器侧 | **相同**（手动绑一次 + 消费） | **相同** |

**A → C 的迁移只动客户端那 10 行 + 删一个 TargetActor 资产**，服务器侧和消费回调原样保留。所以先做 A 不是技术债，是分阶段。

---

## 8. 和 Plan C 的选择建议

| 你的目标 | 选 |
| --- | --- |
| 跑通双端、能在面试里讲清楚、尽快进入 v0.3.x 的伤害链路 | **A** |
| 想保留 `WeaponTrace` 的球扫手感 / 以后要加穿透、弹道衰减等自定义 | C |
| 想少 spawn Actor、追性能 | C |

按你现在的阶段描述（为了理解双端流程、为实习做准备），**选 A**。把 `WeaponTrace` 留在代码里当 C4 验证射线的工具，顺便保住它已有的通道配置价值。

---

## 9. 威胁模型（这一节建议直接贴进 README）

### 9.1 作弊面不取决于传方向还是传终点

| 方案 | 作弊者能做什么 | 成本 |
| --- | --- | --- |
| 传起点 + 方向 | 改包填任意方向 → 全图自瞄 | 低 |
| 传终点 | 改包填任意终点 → 全图自瞄 | **同样是低** |

**两者作弊面完全相同。** 真正决定安全性的是第三件事：**服务器采信包里的哪一部分**。

| 服务器采信什么 | 精度 | 抗 aimbot |
| --- | --- | --- |
| 包里的 `HitActor` | 最高 | ❌ 直接填敌人 actor，连坐标都不用编 |
| 包里的终点/方向，自己 trace 算命中谁 | 高 | ❌ 给一条穿过敌人头的射线，服务器算出来就是头 |
| 服务器自己复制的控制旋转 | ❌ 等于"首发偏"变成每一发都偏 | ✅ |

结论：**"服务器重算"救不了 aimbot**，它只挡住"直接填 actor"和"填一条射线根本打不到的目标"这类廉价作弊。

### 9.2 根本分界线

> 服务器能验「**不可能**」（穿墙、超距、目标不在场、目标不可见），
> 验不了「**可能但不是我打的**」。
>
> 因为没有任何几何信息能区分"我真的瞄了那里"和"我声称我瞄了那里"。

顺带一个反直觉的事实：**锥角校验对 aimbot 几乎无效**——作弊者的目标本来就在他瞄准方向 ±5° 内，收紧容差只会误伤高延迟玩家。它真正防的是"瞬间转身打身后"。

### 9.3 本项目做什么 / 不做什么

**做（约 30 行）：**

1. **命中谁必须由服务器 trace 决定，绝不用包里的 `HitActor`。** ⚠️ 这是最容易犯的错：`FHitResult` 自带 `HitObjectHandle`，直接拿去 `TakeDamage` 就等于把伤害结算权交给了客户端。
2. 起点 300uu 位移校验 + 终点距离 ≤ `WeaponData->Range` + 视线可达（服务器眼位 → 终点无遮挡）。
3. 最小射击间隔校验。

**不做：**

- 服务器重算 + 延迟补偿（抗 aimbot 的唯一几何手段，需要目标位置历史回溯，整套 state 管理）
- 行为检测 / 反作弊（命中率、爆头率、瞄准角速度分布 —— 属于反作弊体系，不属于开火链路）
- 任何网络加密/包完整性（UE 默认不开 `NetEncryption`；而且改客户端比改包便宜，加密挡住的是更贵的那条路）

**写进文档的一句话：**

> 本项目采用「客户端权威命中 + 服务器可行性校验」模型。防的是穿墙、超距、目标不可见、伪造命中 actor；**不防 aimbot** —— 有效手段只有服务器重算 + 延迟补偿与行为分析，超出本项目范围。

**为什么这么写比多写 200 行校验更值**：面试官问"你怎么防作弊"时，能说出"我知道我防不住什么、为什么"的人，比说"我加了校验"的人可信得多。
