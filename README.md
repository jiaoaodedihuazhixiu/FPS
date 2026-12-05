# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.8** + **GameplayAbilitySystem** 的第一人称射击项目，作为学习与作品集项目维护。

## 当前版本：FPS-v0.3.0（2026.12.04）

本版本主题：**弹药系统 + 战斗 HUD + 开火链路的网络视点同步**（详细记录见 [Docs/Release/v0.3.0.md](Docs/Release/v0.3.0.md)）：

1. **弹药系统（简化模型，非 GAS）**：`AWeapon::AmmoInMag` 复制整数、服务器权威 `ConsumeAmmo()`、`HasAmmo()` 双端拦截空弹匣停火；弹药配置随枪走，换枪天然独立；
2. **战斗 HUD**：准星 + 弹药计数整合在一个 Widget，刷动态材质实例（`Rounds_Current` / `Rounds_Max`），经 `UCombat` 委托驱动，换枪通过 `OnWeaponFirstReplicated` / `OnRep_CurrentWeapon` 自动重绑；
3. **双端视点同步**：`WeaponTrace` 三参重载（视点由调用方提供）；客户端取 CameraManager 真实 POV 本地打表现层射线并 Reliable 上报视点，服务器按「主机相机 → 客户端上报（300uu 位置校验）→ 无参兜底」三级选视点打权威射线；
4. **视点预热流（临时止血）**：装备武器后 20Hz Unreliable 持续推视点，消除跨通道无序导致的首发必歪；终局换 `WaitTargetData` 方案（Plan A，见 `Docs/Design/`）；
5. **修复**：弹药 UI `Rounds_Max` 参数名少个 s 静默失效；Listen Server 主机端弹药 UI 不刷新（新增 `NotifyAmmoChanged()` 手动广播）；客户端弹药未复制恒 0 无法开火；
6. **延后项（有意推迟，非遗忘）**：射线权威（lag comp / 位置历史）、伤害结算、DryFire、换弹系统等，触发条件全部登记在 [Docs/Design/Deferred-Decisions.md](Docs/Design/Deferred-Decisions.md)。

## 分支说明

| 分支 | 实现方式 | 定位 |
| --- | --- | --- |
| `main` | 蓝图主导：武器管理组件、动画蓝图、GAS 能力均在蓝图里搭建 | 日常开发主线 |
| **`cpp-dominant`** | **C++ 主导**：武器的挂载、可见性、Owner 驱动的复制时序全部在 C++ 层实现，蓝图只负责填数据 | 技术参考分支，不合并进 `main` |

`cpp-dominant` 分支存在的意义：把武器系统的"正确做法"用 C++ 固化下来 —— 分层清晰、服务器与客户端行为一致、
全部基于引擎自带的复制与可见性机制，而不是靠蓝图里手连节点去保证。详细说明见
[Docs/Notes/Cpp-Weapon-System.md](Docs/Notes/Cpp-Weapon-System.md)。

## 技术栈

- Unreal Engine 5.8（C++ 与蓝图混合开发）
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
