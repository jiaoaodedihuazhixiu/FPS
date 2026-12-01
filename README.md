# FPS — UE5 GAS 第一人称射击项目

基于 **Unreal Engine 5.8** + **GameplayAbilitySystem** 的第一人称射击项目，作为学习与作品集项目维护。

## 当前版本：FPS-v0.2.6（2026.12.01）

本版本说明（详细记录见 [Docs/Changelog/FPS-v0.2.6.md](Docs/Changelog/FPS-v0.2.6.md)）：

1. **全自动开火**：开火能力拆三层 —— `GA_Fire_Base`（公共链路）+ `GA_SemiAuto` / `GA_FullAuto`（模式差异）；全自动用定时器循环 `FireOnce`，FP 蒙太奇按射速同步每发重启（半自动固定速率 1.0、带混出；全自动速率 = 段长 / 射速间隔、零混出）；
2. **能力授予管线接通**：`StartAbilities` + `WeaponData.AbilitiesToGrant` 合并授予，InputID 由各 GA 的 C++ 构造函数自设，删除 demo 硬编码授予；
3. **TP 蒙太奇恢复**：走 `GC_Fire_ThirdPerson` 逐发触发（将就用，将来迁 `ABP_ThirdPerson` 状态机）；
4. **已知问题（只记录，不修复）**：`AM_MM_Rifle_Fire` 缺 `DefaultSlot`（临时加轨道解决）；第一、第三人称弹道不匹配；原地转身 bug；第三人称开火时 FABRIK 插槽处左手前后抽搐；
5. **下一步（v0.3.0）**：先解决弹道不匹配（与设置准星一起做），再攻能力与属性。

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
