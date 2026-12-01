# FPS-v0.2.5

> 开火表现层管线落地：`FireOnce` 从只有服务器端射线改为双端射线 —— 「客户端本地预测射线 + 第一人称表现」与「服务器射线 + GameplayCue 多播」两条路径；新增 `Weapon::FireEffect` 统一表现出口；命中 SurfaceType 贯通至表现层；`GC_Fire_ThirdPerson` 由纯蓝图升级为 C++ Burst cue；表现层基本补全：枪口特效 / 音效 / 命中特效 / 武器 FireMontage 在蓝图 `FireEffect` 中实现，角色 FP / TP 蒙太奇在 C++ 中实现（FP 本地播放，TP 放入 GameplayCue）。下一步：实现全自动开火与全自动下对应蒙太奇的调整；完成后版本号进入 v0.3.x，该版本主要针对能力与属性。

## 本版本范围

- 开火表现层双路径拆分：客户端本地预测射线 + 第一人称表现（本机即时反馈），服务器射线 + `GameplayCue.Fire.ThirdPerson` 多播（所有模拟代理看到第三人称表现）；
- `Weapon::FireEffect`（BlueprintImplementableEvent）作为武器表现层统一出口：命中点 / 命中法线 / SurfaceType / 是否第一人称一次传齐，资产包里的蓝图特效经此挂接；
- 命中物理表面贯通：新增 `Character` / `Concrete` / `Glass` 三种 PhysicalSurface，经 `FGameplayCueParameters.RawMagnitude` 随 cue 传递，供命中特效按材质分支；
- `GC_Fire_ThirdPerson` 由纯蓝图 cue 升级为 C++ `UGameplayCueNotify_Burst` 子类：按「执行端本机视角」选择 FP / TP 网格，本类零资产引用，播什么全由当前武器的 `WeaponData` 决定；
- 开火蒙太奇接入：FP 蒙太奇在本地预测路径播放（`bLocallyControlled` 门控），TP 蒙太奇在 cue 的 `OnExecute` 内播放（多播后每台机器本地执行，天然具备复制语义）；
- 修复：单机 / listen server 下 FP 蒙太奇被 `!bAuthority` 门控挡死（本机从不执行）、TP 蒙太奇只在服务器本地播放（无复制，其他端不可见）的问题。

## 源码

- `GA_Fire_Base.cpp/.h`：`FireOnce` 重构——`bLocallyControlled` 时先播 FP 蒙太奇（`WeaponData.FirstPersonMontages.FireMontage` → FP arms），非权威端再打本地预测射线走 `PlayFirstPersonPresentationLayer`；服务器端打射线走 `PlayThirdPersonPresentationLayer`（`ExecuteGameplayCue`）。新增 `GetImpactSurfaceType`（命中 PhysMaterial → SurfaceType，缺省 `SurfaceType_Default`）与两个表现层函数声明；
- `GC_Fire_ThirdPerson.cpp/.h`（新增）：C++ Burst cue，`GameplayCueTag` 用 native tag 构造函数期绑定；`OnExecute` 内从 `WeaponData.ThirdPersonMontages.FireMontage` 取 TP 蒙太奇在角色 TP mesh 播放，并按 `IsLocallyControlled` 选网格后转发 `Weapon::FireEffect`；
- `Weapon.h/.cpp`：新增 `FireEffect` BlueprintImplementableEvent；`WeaponTrace` 未命中时把 `ImpactPoint` 设为射线终点（表现层始终有落点）；注释掉 debug 射线绘制；
- `WeaponData.h`：新增 `FireRatePerSecond`（默认 10，本版本未接入）、`FireSound`、`MuzzleFlash`、`MuzzleSocketName` 表现层数据槽；
- `FPSTags.h/.cpp`：新增 native tag `GameplayCue.Fire.ThirdPerson`；
- `GASCharacter.cpp`：`BeginPlay` 对非本机控制角色补 `InitAbilityActorInfo`（模拟代理端 ASC 就绪，cue 才能被接收）；
- `FPS.Build.cs`：新增 `Niagara`、`PhysicsCore` 模块依赖；
- `Config/DefaultGame.ini`：注册 `GameplayCueNotifyPaths = /Game/GAS/GameplayCues`；`Config/DefaultEngine.ini`：新增三种 PhysicalSurface 及 GC 类改名、蒙太奇回调函数改名的重定向。

## 资产

- `DA_Pistol` / `DA_Rifle`：填满蒙太奇槽位（FP / TP / 武器本体 × Fire / Equip / Reload）与表现层数据；
- `GC_Fire_ThirdPerson`（新增，C++ cue 资产）；`BP_GC_Fire_ThirdPerson` 删除；
- `B_WeaponImpacts` 修改（命中特效按 SurfaceType 分支开工）；
- `BP_WeaponBase` / `BP_Pistol` / `BP_Rifle`：实现 `FireEffect`；`BP_GASCharacter` / `ABP_ThirdPerson` / `AM_MM_Rifle_Fire` 同步修改。

## 本版本边界

- 开火仍是**单发**（按一下打一发）；`FireRatePerSecond` 已声明但未接入，全自动留待下一版本；
- 未接弹药消耗（cost）与冷却（cooldown）——`CommitAbilityCost` / 冷却 GE 均不在本期范围；
- 枪口特效 / 音效 / 命中特效与武器 FireMontage 在各武器蓝图 `FireEffect` 中实现（挂载资产包蓝图资产），本说明的源码部分只覆盖 C++ 侧管线；
- **已知问题**：原地转身不修复，以后版本说明不再提及；第一人称与第三人称的弹道不匹配（射线起点不同），打算下个版本处理；
- 能力授予仍是 demo 临时方案（`PossessedBy` 里直接授 C++ 类），待 GA 蓝图子类到位后替换；
- **下一步**：实现全自动开火（激活期间按 `1 / FireRatePerSecond` 循环 `FireOnce`，松手停火）与全自动下对应蒙太奇的调整；完成后版本号进入 **v0.3.x**，该版本主要针对能力与属性（伤害链路 `Data.Damage` → `Health`、弹药 / 换弹、能力授予正规化）。
