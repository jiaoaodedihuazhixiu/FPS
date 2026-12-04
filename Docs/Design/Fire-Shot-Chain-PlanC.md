# 开火链路重构：方案 C 预览（用 GAS TargetData 传「终点」）

> **状态**：设计预览，未落码
> **目标版本**：v0.3.0
> **关联问题**：首发偏（7a）、视点传输跨通道无序（7b/7c）、方向裸信（6）、弹药预测（5）
> **关联代码**：`Source/FPS/Private/AbilitySystem/GameplayAbilities/Fire/GA_Fire_Base.cpp:131`、`Source/FPS/Public/Weapon/Weapon.h:57`、`Source/FPS/Private/AbilitySystem/GameplayAbilities/Fire/GA_FullAuto.cpp:11`

---

## 0. 摘要

**一句话**：客户端用真实相机 POV 打射线，把 **完整的 `FHitResult`（含终点）** 打包成 `FGameplayAbilityTargetData_SingleTargetHit`，走 `UAbilitySystemComponent` 的**预测键通道**上报；服务器收到包才判定这一发，并在后续阶段用「自己的眼位 → 客户端终点」做验证射线。

**为什么能治首发偏**：终点是自描述的世界坐标，服务器不需要重建客户端的取景参数，也就不存在「基准不同」这个误差源。

**不做什么**：
- 不用 `AGameplayAbilityTargetActor_*`（不 spawn TargetActor，保留现有 `AWeapon::WeaponTrace`）
- 不设 `ShouldProduceTargetDataOnServer = true`（那会退回服务器滞后+量化视点，等于把病扩散到每一发）
- 不改 `GC_Fire_ThirdPerson` / `FireEffect`（表现层本轮不动）

---

## 1. 问题回顾

| 现象 | 根因 | 证据 |
| --- | --- | --- |
| 每轮**第一发**明显打偏，后续发正常 | 首发时服务器拿不到客户端视点，退化到 `WeaponTrace(OutHit)`（角色眼位 + 复制的控制旋转，pitch 被压成 1 字节 `RemoteViewPitch`），与客户端相机 POV 是**两套基准** | `GA_Fire_Base.cpp:196-213`、`Weapon.cpp:116-161` |
| 后续发"偶尔"也偏一点 | 服务器用的是**上一发**的视点（时移 1 个射击间隔），非基准问题 | 同上 |
| 首发的视点上报与激活 RPC 无先后保证 | `ServerWeaponStartViewPoint` 在 `AWeapon` 上，激活 RPC 在 ASC 上，**不同 actor → 不同通道 → 无序** | `Weapon.h:57-58` |
| 改包可任意指定瞄准方向 | 校验只覆盖起点（300uu 球），方向零校验 | `Weapon.cpp:200-216` |
| 弹药显示与服务端可能在 RTT 窗口内不一致 | 客户端无预测、服务器值不变则不复制 | `Weapon.h:36-48`、`Weapon.cpp:244-251` |

---

## 2. 为什么是 TargetData（而不是裸 RPC 或 WaitTargetData）

| 方案 | 传输有序 | 带终点 | 需 SpawnActor | 与现有 `WeaponTrace` 兼容 | 结论 |
| --- | --- | --- | --- | --- | --- |
| 现状：裸 RPC 传起点+方向 | ❌ 跨通道 | ❌ | ❌ | ✅ | 要改掉 |
| 每发 `WaitTargetData` + TargetActor | ✅ | ✅ | ✅ 每发一个 | ❌ 要换成 TargetActor 自己打射线 | 备选（A 形态） |
| `ShouldProduceTargetDataOnServer = true` | ✅ | ✅ | 服务器端 | ❌ | **禁止**（精度换安全，且是全局劣化） |
| **C：手搓 `FHitResult` + ASC 的 target data 通道** | ✅ | ✅ | ❌ | ✅ | **推荐** |

### 引擎事实（UE 5.9，已核对源码）

1. **同通道有序**：`ServerTryActivateAbility`（激活）与 `ServerSetReplicatedTargetData`（射击数据）都是 `UAbilitySystemComponent` 上的 `Server, Reliable` RPC → 同一个 actor 的通道 → **有先后保证**。而激活 RPC 先发、本地 `ActivateAbility` 后跑（`AbilitySystemComponent_Abilities.cpp:1941` vs `:1956/:1965`），所以「首发的包永远晚于激活到达」这件事是确定的，不再是概率问题。
2. **数据先到也不会丢**：`ServerSetReplicatedTargetData_Implementation` 会把数据缓存进 `AbilityTargetDataMap`（`AbilitySystemComponent_Abilities.cpp:4012-4030`），能力激活后用 `CallReplicatedTargetDataDelegatesIfSet` 补刷。首发因此天然免疫乱序。
3. **缓存是单槽、后写覆盖**：同一个 `(SpecHandle, ActivationPredictionKey)` 只有一份 `TargetData`（`:4024`）。但委托一旦绑上，每来一发都会**立即同步广播**（`:4030`），稳态下不存在覆盖。只有「激活严重迟到 > 1 个射击间隔」才可能丢中间的发——退化行为是少算发，不会崩。
4. **委托按 `(SpecHandle, ActivationPredictionKey)` 索引**：一次激活内（整个连发过程）是同一个 key，所以**一次绑定覆盖整轮连发**。
5. **内置结构够用**：`FGameplayAbilityTargetData_SingleTargetHit` 内含 `FHitResult`，带 `NetSerialize`（`GameplayAbilityTargetTypes.h:558-652`），空命中用 `bBlockingHit`/`bHasHitResult` 区分，不需要自定义 USTRUCT。

---

## 3. 目标链路

```text
客户端（本机，唯一射速来源）
  FireOnce()
    ├─ 相机 POV 射线（WeaponTrace）        ← 与现在相同，首发也是相机
    ├─ PlayFirstPersonPresentationLayer    ← 只出枪口/音效/弹线（预测表现）
    └─ SubmitShot(Hit)
          ├─ HasAuthority?（监听主机）→ 直接 ResolveShot(Hit)
          └─ 否则 → FScopedPredictionWindow + CallServerSetReplicatedTargetData
                                  │
                                  ▼（ASC 同通道，可靠有序）
服务器
  ActivateAbility()  → 绑 AbilityTargetDataSetDelegate + 补刷缓存
  OnShotDataReplicated(Data, Tag)
    ├─ VerifyShot(ClientHit, OutVerified)     ← C4 阶段填充，C1 先恒 true
    ├─ PlayThirdPersonPresentationLayer(OutVerified)   ← GameplayCue 多播
    └─ CurrentWeapon->ConsumeAmmo()
```

**服务器不再自己打枪**：远程客户端的 `ActivateAbility` 里不再调 `StartFire()`；首发由客户端的第一份 target data 驱动。监听主机因为「权威 + 本机控制」，走 `SubmitShot` 的本地直通分支，体验与现在一致。

---

## 4. 文件级改动清单

| 文件 | 函数 / 成员 | 动作 | 说明 |
| --- | --- | --- | --- |
| `Source/FPS/Public/Weapon/Weapon.h` | `ServerWeaponStartViewPoint` | **删** | 被 target data 取代 |
| 同上 | `ClientViewLocation` / `ClientViewDirection` | **删** | 视点不再是跨发复用的状态 |
| 同上 | `WeaponTrace(FHitResult&, Start, Dir)` | 保留 | 客户端预测射线继续用它 |
| 同上 | `WeaponTraceSegment(FHitResult&, Start, End)` | **新增** | 给 C4 的验证射线用；复用同一套 `ECC_Weapon` 通道 / `TraceRadius` / `ResponseParams` |
| 同上 | （可选）`uint32 ProcessedShots` | C3 新增 | 弹药 ack 的复制字段 |
| `Source/FPS/Public/AbilitySystem/GameplayAbilities/Fire/GA_Fire_Base.h` | `FireOnce()` | 改语义 | 从"打一发"变成"打一发并上报"，仅本机调用 |
| 同上 | `SubmitShot(const FHitResult&)` | **新增** | 唯一出弹口：权威直通 / 客户端上报 |
| 同上 | `OnShotDataReplicated(const FGameplayAbilityTargetDataHandle&, FGameplayTag)` | **新增** | 服务器端每发回调 |
| 同上 | `ResolveShot(const FHitResult&)` | **新增** | 收敛后的判定入口（表现 + 扣弹 + 未来的伤害） |
| 同上 | `VerifyShot(const FHitResult&, FHitResult&) const` | C4 新增 | 服务器验证射线 |
| 同上 | `FDelegateHandle ShotDataDelegateHandle` | **新增** | EndAbility 时解绑 |
| `Source/FPS/Private/.../GA_Fire_Base.cpp` | `FireOnce` | 重写 | 去掉 `bAuthority` 双分支与 `bHasViewpoint` 三选一 |
| 同上 | `ActivateAbility` | 改 | 绑委托 + 补刷；远程客户端不调 `StartFire` |
| 同上 | `EndAbility` | 改 | 解绑委托；客户端清 pending（C3） |
| `Source/FPS/Public/.../Fire/GA_FullAuto.h` | `StartFire/StopFire` | 改 | 定时器只在"本机"挂：`!HasAuthority \|\| IsLocallyControlled` |
| `Source/FPS/Private/.../Fire/GA_FullAuto.cpp` | `OnFireTimer` | 保留 | 自清兜底继续用 |
| 同上 | （可选）`Watchdog` | C2 新增 | 服务器端 N 个间隔没收到包 → `EndAbility` |
| `Source/FPS/Private/AbilitySystem/GameplayCues/Burst/GC_Fire_ThirdPerson.cpp` | — | 不动 | 本轮不碰表现层 |

**无新增文件**（若 C3 决定用自定义 target data 携带 seq，则新增一个 USTRUCT，见 §7.3 备选）。

---

## 5. 接口草案

### 5.1 唯一出弹口

```cpp
// 每发开火的唯一出口。客户端调它上报，权威端调它直判。
void UGA_Fire_Base::SubmitShot(const FHitResult& ClientHit)
{
    if (HasAuthority(&CurrentActivationInfo))
    {
        ResolveShot(ClientHit);          // 监听主机：本地相机结果直接算数，零延迟
        return;
    }

    UAbilitySystemComponent* ASC = CurrentActorInfo->AbilitySystemComponent.Get();
    if (!ASC) { return; }

    FGameplayAbilityTargetDataHandle Handle;
    Handle.Add(new FGameplayAbilityTargetData_SingleTargetHit(ClientHit));

    FScopedPredictionWindow ScopedPrediction(ASC, /*CanGenerateNewKey=*/true);
    ASC->CallServerSetReplicatedTargetData(
        CurrentSpecHandle,
        CurrentActivationInfo.GetActivationPredictionKey(),
        Handle,
        FGameplayTag(),                  // ApplicationTag 暂无用途
        ASC->ScopedPredictionKey);
}
```

> `FScopedPredictionWindow` 不能省：`UAbilityTask_WaitTargetData::OnTargetDataReadyCallback` 就是在窗口内调这个函数的（`AbilityTask_WaitTargetData.cpp:280-288`）。

### 5.2 服务器接收

```cpp
// ActivateAbility 里绑一次；整个连发共用同一个 (SpecHandle, ActivationPredictionKey)
ShotDataDelegateHandle = ASC->AbilityTargetDataSetDelegate(
        CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey())
    .AddUObject(this, &UGA_Fire_Base::OnShotDataReplicated);

// 补刷"数据比委托先到"的窄窗口。⚠️ 只能调一次，见 §7.2
ASC->CallReplicatedTargetDataDelegatesIfSet(
        CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey());

// EndAbility 里解绑，否则 InstancedPerActor 会在下一次激活重复绑，一发变两发
ASC->AbilityTargetDataSetDelegate(...).Remove(ShotDataDelegateHandle);
```

### 5.3 每发判定

```cpp
void UGA_Fire_Base::OnShotDataReplicated(
        const FGameplayAbilityTargetDataHandle& Data, FGameplayTag ActivationTag)
{
    if (!IsActive() || !IsValid(CurrentWeapon)) { return; }

    const FGameplayAbilityTargetData* Raw = Data.Num() > 0 ? Data.Get(0) : nullptr;
    if (!Raw || !Raw->HasHitResult()) { return; }
    const FHitResult* ClientHit = Raw->GetHitResult();
    if (!ClientHit) { return; }

    FHitResult Verified = *ClientHit;
    if (!VerifyShot(*ClientHit, Verified)) { return; }   // C1 阶段恒 true

    ResolveShot(Verified);
}

// 收敛点：表现 + 扣弹（+ 未来的伤害 GE）
void UGA_Fire_Base::ResolveShot(const FHitResult& Hit)
{
    PlayThirdPersonPresentationLayer(Hit);
    CurrentWeapon->ConsumeAmmo();
}
```

### 5.4 验证射线（C4）

```cpp
bool UGA_Fire_Base::VerifyShot(const FHitResult& ClientHit, FHitResult& OutVerified) const
{
    // ① 距离：|ClientHit.Location - 服务器眼位| <= WeaponData->Range + 容差
    // ② 视线：WeaponTraceSegment(RayHit, 服务器眼位, ClientHit.Location)
    //         打穿 = 报告点在墙后 → 判无效（或钳到 RayHit 的命中点）
    // ③ 角度：终点方向与服务器控制旋转夹角 <= 锥角（容差按实测 RTT 定，见 §9）
    // ④ 命中物：RayHit 的 actor 与 ClientHit 的 actor 一致或属于同一碰撞体
    return true;
}
```

---

## 6. 时序对照：现状 vs 方案 C

| | 现状 | 方案 C |
| --- | --- | --- |
| 首发的数据来源 | 服务器眼位（不同基准） | 客户端相机（与后续发同源） |
| 首发与激活的先后 | 概率（跨通道） | 确定（同通道 + 缓存兜底） |
| 服务器打枪的驱动 | 自己的定时器 | 客户端上报的每一发 |
| 服务器知道的命中信息 | 起点 + 方向 | 完整 `FHitResult`（终点 / 法线 / 命中物 / 骨骼名） |
| 联网开销 | 每发 1 条 Reliable 小 RPC（~24B） | 每发 1 条 Reliable 包（`FHitResult::NetSerialize`，约几十字节） |
| 待删的概念 | — | `ClientViewLocation` / `bHasViewpoint` / `IsZero()` 哨兵 |

---

## 7. 坑（按踩到的概率排序）

### 7.1 委托必须解绑
`InstancedPerActor` 的能力实例是复用的。`AddUObject` 的绑定挂在 `AbilityTargetDataMap` 里的 `FAbilityReplicatedDataCache` 上（`:4145-4148`），**不随能力结束自动清除**。不解绑 → 第二次激活时一发数据触发两次回调 → 双倍扣弹/双倍伤害。必须保存 `FDelegateHandle` 并在 `EndAbility` 里 `Remove`。

### 7.2 `CallReplicatedTargetDataDelegatesIfSet` 只能调一次
它广播缓存数据后**不清空缓存**（`:4090-4111`），反复调用会把同一发重复投递。只在绑委托之后立刻调一次，专门吃掉「数据先到」那个窄窗口。

### 7.3 缓存单槽 → 迟到激活会丢中间发
`:4024` 是赋值覆盖。若服务器激活比客户端晚超过一个射击间隔，只有最后一发会被处理。退化是「少算发」，不是崩溃。**不额外处理**，但要在 C2 的 watchdog 里观测。

> 若将来需要严格不丢（比如做连发计数成就），再考虑自定义 `FFPSShotTargetData : public FGameplayAbilityTargetData_SingleTargetHit` 携带 `ShotSeq`。代价：必须同时 override `GetScriptStruct()`（否则反序列化会按基类重建）、在 `TStructOpsTypeTraits` 里声明 `WithNetSerializer = true`、并自己实现 `NetSerialize` 调 `Super` 后再串一个字段（参考 `GameplayAbilityTargetTypes.cpp:219-244`）。**C1/C2 不做**，C3 视 ack 方案再定。

### 7.4 别用 `ShouldProduceTargetDataOnServer = true`
一旦为真，数据由服务器自己产生，用的就是服务器那套滞后+量化视点——首发偏会变成**每一发都偏**，而且是"看起来很安全"的隐蔽劣化。

### 7.5 `ServerSetReplicatedTargetData_Validate` 不做任何实质校验
它只检查数据指针非空（`AbilitySystemComponent_Abilities.cpp:4033-4045`）。**安全责任完全在 `VerifyShot` 里**，不要因为"走了 GAS 官方通道"就以为安全了。

### 7.6 服务器端的 `ActivateAbility` 不能再打首发
现在 `ActivateAbility` 无条件 `StartFire()`（`GA_Fire_Base.cpp:78`）。改成包驱动之后，服务器为远程客户端激活时**只绑委托、不开枪**，否则每轮连发多打一发（多扣一发弹、多播一次 Cue）。

### 7.7 定时器的挂载条件要重写
`UGA_FullAuto::StartFire` 现在两端都挂定时器。改成只在「本机」挂：
- 专用客户端：`!HasAuthority` → 挂
- 监听主机：`HasAuthority && IsLocallyControlled` → 也要挂（它的 ASC 就是本机的那个）
- 专用服务器：都不满足 → 不挂

写成 `if (!HasAuthority(&CurrentActivationInfo) || IsLocallyControlled())` 这类复合条件即可，不要写成 `if (!HasAuthority)`——那会让主机不开火。

### 7.8 能力中途结束时的在途包
`EndAbility` 之后到达的 target data 仍会被缓存（key 是旧的预测键），没人消费。C1 无副作用；C3 上 ack 后要在 `EndAbility` 里把客户端的 pending 清零（`Sent = Processed`），否则显示值会残留偏移。

### 7.9 `FHitResult` 会是默认值的情况
客户端 `WeaponTrace` 在 `!WeaponData` 时直接 return 不动 `OutHit`（`Weapon.cpp:118-121`）→ `ImpactPoint` 为 (0,0,0)。打包前应判 `bBlockingHit`：没命中就发一个 `bBlockingHit=false` 的结果（`HitResult.Location = TraceEnd` 也可），不要让服务器收到"世界原点命中"。

---

## 8. 分期提交

| 提交 | 内容 | 可回滚点 | 验收门槛 |
| --- | --- | --- | --- |
| **C1 传输替换** | `SubmitShot` / `OnShotDataReplicated` / `ResolveShot` 上线；删 `ServerWeaponStartViewPoint` 与两个视点字段；`VerifyShot` 恒 true | 单文件回滚即可，行为等价于"每发都用了正确视点" | 首发偏消失（§9 全部通过） |
| **C2 收包判定** | 服务器不再 `StartFire`；`GA_FullAuto` 定时器只在本机挂；加 watchdog | 回到 C1 | 连发时服务器扣弹数与客户端一致；服务器不发空枪 |
| **C3 弹药 ack** | `ProcessedShots` 复制 + 客户端 pending 预测；`EndAbility` 清零 | 回到 C2（弹药回到纯权威） | 打空弹匣全程 HUD 无回跳；200ms 延迟下末发不闪 |
| **C4 验证射线** | `VerifyShot` 实装 + `WeaponTraceSegment` | 回到 C3（信任客户端） | 正常玩家不误伤；伪造远点/穿墙点被判无效 |

**C1 单独就能消掉你看到的那个现象**，且不改任何玩法数值——这是最划算的一刀。

---

## 9. 验收方法

1. **首发对齐**（最关键）：贴近墙角，对着垂直边缘开枪。边缘对横向误差最灵敏——现在首发会打到墙的另一侧，修完应与第二发落点重合（容差 ≈ 1 个射击间隔内的位移）。
2. **主机 / 客户机对照**：PIE 第一个玩家（监听主机）本来就准，第二个客户端修完应与之无差异。
3. **网络模拟**：`Net PktLag=200` + `PktLagVariance=50`，连发 10 发，观察弹孔是否成一条线（现在第一发会明显外挂）。
4. **日志对照**：临时在服务器 `ResolveShot` 里打印 `Hit.TraceStart`，与客户端 `GetPlayerViewPoint` 对比——修完应**完全相等**（因为数据就是客户端给的），而不是"接近"。
5. **回归**：`Net PktLoss=5` 下连发不应出现"服务器比客户端少扣/多扣"。

---

## 10. 遗留与不做

- **不做瞄准预览管线**：不用 TargetActor 就意味着没有 `StartTargeting/ConfirmTargeting` 那套（以后做手雷/火箭需要单独上，届时可以混用 A 形态）。
- **不做服务器重演整轮扫射**：服务器只判定收到的包，不做"回放补算"。
- **伤害结算仍是 TODO**：`ResolveShot` 是未来接伤害 GE 的挂点，本轮只接表现 + 扣弹。
- **表现分层（7d）不在本轮**：FP 弹线仍从武器 socket 画、弹孔仍来自服务器结果。若 C1 之后仍有"看着偏"的观感，那是表现层问题，需单独立项。
- **验证射线的锥角容差**必须拿实测 RTT 分布来定，早定只能是拍脑袋——所以 C4 放最后。
