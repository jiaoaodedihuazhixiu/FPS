# 版本记录

> **项目**：FPS（`D:\Unreal Engine Project\FPS`）
> **引擎**：UE 5.9（引擎目录 `D:\Unreal Engine\UE_5.9`）
> **版本格式约定**：标签统一写作 `FPS-v<主>.<次>.<修订>`，例如 `FPS-v0.1.0`。标签指向**含该版本说明的提交**。
> **记录约定**：本文件只做索引，一行一版，最新在最上面。每个版本的详细说明在 `Docs/Changelog/FPS-v<版本>.md`，**写完不再修改**；发版时新建说明文件、在本表加一行、把标签打在该提交上，并**默认在 GitHub 为该标签创建 Release**（正文引用版本说明全文）。
> **仓库约定**：本项目保存在本地仓库并推送至 GitHub 远端（`origin`）。

---

## 版本索引

| 版本 | 日期 | 摘要 | 说明文件 |
| --- | --- | --- | --- |
| `FPS-v0.3.7` | 2026.12.17 | 耐力恢复闭环（服务器权威 `GA_Recovering_Stamina` + 周期 `GE_Recovering_Stamina` + 本地预测显示 `PredictedStaminaComponent` / HUD 绑定）；Dash 扣耐力前预测显示、预测拒绝回滚、死亡与满值结束；弹药拾取原型（`BP_AmmoPickUp` + `AddReserveAmmo` + `Pickup` 碰撞配置）；弹药明确不做客户端预测、元素射击设计基线；下一步清理恢复原型并完善拾取物 / 随机刷枪与 TargetData 规范化 | [FPS-v0.3.7](Docs/Changelog/FPS-v0.3.7.md) |
| `FPS-v0.3.6` | 2026.12.15 | GAS 武器切换闭环：滚轮轴输入经 payload 触发 LocalPredicted `GA_CycleWeapon`；按复制库存中 `CurrentWeapon` 的实际索引循环选枪（修复第二次切换失效）；服务器权威换装、旧武器技能移除 / 新武器技能授予；客户端预测不主动 `EndAbility`，由服务器第三人称 Equip 蒙太奇驱动生命周期并复制结束（修复客户端第一 / 第三人称动画丢失）；`EquipWeapon()` 主动刷新 UI（修复预测端 RepNotify 被跳过导致切枪后 UI 不更新）；Fire / Aim / Reload 增加 `State.Cycling` 互斥；换弹统一为服务器驱动结束；下一步 `GE_RecoverStamina`、场景随机刷枪 / 拾取补充备弹与武器射线检测 TargetData 规范化 | [FPS-v0.3.6](Docs/Changelog/FPS-v0.3.6.md) |
| `FPS-v0.3.5` | 2026.12.12 | GAS 换弹闭环（输入 → 双端蒙太奇 → 服务器 CommitReload → 复制 → UI）；弹匣 / 备弹数据模型与 OwnerOnly 复制；新增 ReserveAmmo 独立“弹匣数／备弹数”控件；统一弹药通知并修复服务器初始 30/0；Fire / Aim / Reload 状态互斥；下一步武器切换，随后 GE_RecoverStamina 与弹药拾取收尾 v0.3.x，再进入元素设计 | [FPS-v0.3.5](Docs/Changelog/FPS-v0.3.5.md) |
| `FPS-v0.3.4` | 2026.12.10 | UI 初始化时序修正（PlayerState 就绪通知 + 一次性 HUD 初始化）；死亡检测 / GA_Death / GE_Death 与布娃娃、掉枪、死亡相机；完整重生链路（销毁旧 Pawn → PlayerStart → 新 Pawn → Reset GE）；基础技能授予修正；武器技能改由 SpecHandle 授予与清除，避免 Fire / Aim 残留和重复授予；UI 基础类与命名重定向整理；下一步完善换弹并增加耐力自动回复 GE | [FPS-v0.3.4](Docs/Changelog/FPS-v0.3.4.md) |
| `FPS-v0.3.3` | 2026.12.08 | ASC 归属迁移（ADR-001 落地第 1–4 步）：ASC / AttributeSet 迁到新建的 `GASPlayerState`（Mixed 复制，`OwnerActor` 与 `AvatarActor` 正式分离），`StartAbilities` 随 PS 生命周期授予一次，武器能力改走 `EquipWeapon` 装备事件；`UCombat` 统一 `GetOwnerASC` 接口出口（5 处切换）；**★ `GetComponentByClass<ASC>` 迁移后静默返回 null 不报错**；已知问题：客户端 UI 属性读数异常，下版本按 Widget / WidgetController / HUD 三层重构解决；死亡重生顺延 | [FPS-v0.3.3](Docs/Changelog/FPS-v0.3.3.md) |
| `FPS-v0.3.2` | 2026.12.07 | 冲刺能力落地（本机算方向经 TargetData 随激活上报 + RootMotion 位移 + 体力门槛）；cost / cooldown 改走 5.9 原生 `ApplyCooldown` / `ApplyCost` 覆写，数值全走 SetByCaller（`Cooldown.Dash` / `Data.Cost.Dash`）；半自动首发射速修正（`ResolveWeaponData`）；**★ GE 的 SetByCaller 键必须填 `DataTag`，`DataName` 不填标签**，填错则 magnitude 静默按 0 算；下一步 ASC 移植到 PlayerState | [FPS-v0.3.2](Docs/Changelog/FPS-v0.3.2.md) |
| `FPS-v0.3.1` | 2026.12.06 | 属性集重构（BaseAttributeSet 四组八属性：Health / Stamina / WalkSpeed / DamageMultiplier，PreAttributeChange 钳制 + 复制回写）；伤害结算链路（FireOnce 命中后 ApplyDamageEffect，DamagePerAmmo 经 SetByCaller 写 Data.Damage）；半自动射速冷却（GE_SemiAutoCooldown + Cooldown.Weapon.SemiAuto，走原生 CheckCooldown）；HUD 血条升级 W_PlayerStates；Reticle 拼写修正；下一步冲刺耗耐力 + 死亡重生 | [FPS-v0.3.1](Docs/Changelog/FPS-v0.3.1.md) |
| `FPS-v0.3.0` | 2026.12.04 | 弹药系统（武器 Actor 复制整数，非 GAS）；战斗 HUD（准星 + 弹药计数动态材质）；开火链路双端视点同步（客户端上报 + 服务器三级视点选择 + 300uu 校验）；视点预热流止血首发偏（终局换 WaitTargetData）；修复 Rounds_Max 参数名、主机端弹药 UI 不刷新、客户端弹药未复制 | [v0.3.0](Docs/Release/v0.3.0.md) |
| `FPS-v0.2.6` | 2026.12.01 | 全自动开火：开火能力拆三层（Fire_Base / SemiAuto / FullAuto），定时器循环 + FP 蒙太奇射速同步；能力授予管线接通（StartAbilities + AbilitiesToGrant，InputID 由构造函数自设），删除 demo 授予；TP 蒙太奇恢复走 GameplayCue；已知问题：AM_MM_Rifle_Fire 缺 DefaultSlot（临时加轨道）、FP/TP 弹道不匹配、原地转身、开火时左手抽搐；下一步 v0.3.0 弹道匹配 + 准星 | [FPS-v0.2.6](Docs/Changelog/FPS-v0.2.6.md) |
| `FPS-v0.2.5` | 2026.12.01 | 双端射线检测（本地预测 + 服务器双路径）；表现层基本补全：枪口特效 / 音效 / 命中特效 / 武器 FireMontage 走蓝图 FireEffect，角色 FP / TP 蒙太奇走 C++（TP 入 GameplayCue）；已知问题：FP / TP 弹道起点不匹配待下版本处理；下一步全自动与蒙太奇调整，之后进 v0.3.x 攻能力与属性 | [FPS-v0.2.5](Docs/Changelog/FPS-v0.2.5.md) |
| `FPS-v0.2.4` | 2026.11.28 | 动画基本完成：Aim Offset / 原地转身 / FABRIK 持枪 IK / 瞄准 FOV；新增 Enums 文件夹与 ETurnInPlaceEnum；原地转身存在 bug（非项目重点，不修复）；下一步添加蒙太奇、完善 GA_Fire_Base（cooldown、全自动模式） | [FPS-v0.2.4](Docs/Changelog/FPS-v0.2.4.md) |
| `FPS-v0.2.3` | 2026.11.26 | GA_Aim_Base 完成 Activate/End（按住瞄准、松开结束，本地预测）；Combat 新增复制变量 bIsAiming 辅助 ABP Blend Poses by Bool；新增第一人称瞄准动画；下一步补瞄准视野（FOV）与瞄准偏移（Aim Offset） | [FPS-v0.2.3](Docs/Changelog/FPS-v0.2.3.md) |
| `FPS-v0.2.2` | 2026.11.25 | GA_Fire_Base 与 Weapon 完成射线检测（球形扫描 + ECC_Weapon 通道）；GameplayTag 迁移为 C++ native tag（FPSTags）；新增 GA_Aim_Base / GA_Dash_Base 骨架；下一步补动画与 PlayMontageAndWait | [FPS-v0.2.2](Docs/Changelog/FPS-v0.2.2.md) |
| `FPS-v0.2.1` | 2026.11.22 | **备份版本，无新功能**：存档武器双网格挂载链路；记录第三人称步枪歪斜根因（socket 挂在指骨 middle_01_r），修复待原素材到位后实施 | [FPS-v0.2.1](Docs/Changelog/FPS-v0.2.1.md) |
| `FPS-v0.2.0` | 2026.11.20 | 放弃全蓝图 GA 方案，确立 C++ 主干 + 蓝图表现混合架构；新增 FPSAttributeSet / GA_Base / GA_Fire_Base / UCombat，删除蓝图开火族与 GA_Dash；开火链路暂不可用 | [FPS-v0.2.0](Docs/Changelog/FPS-v0.2.0.md) |
| `FPS-v0.1.1` | 2026.11.16 | GA_FireModeBase 开火流程；新增 Projectile 通道与 Bullet 预设，修掉子弹被自身射线命中导致的准星上跳 | [FPS-v0.1.1](Docs/Changelog/FPS-v0.1.1.md) |
| `FPS-v0.1.0` | 2026.11.15 | 项目初始化：角色 / 武器基础设置、武器数据类、角色控制器与能力基类 | [FPS-v0.1.0](Docs/Changelog/FPS-v0.1.0.md) |

## 发版流程

1. 代码与资产改完、自测通过；
2. 新建 `Docs/Changelog/FPS-vX.Y.Z.md`，按「本版本范围 / 源码 / 资产 / 本版本边界」四段写；
3. 在上面索引表**最上面**加一行；
4. 提交，然后 `git tag -a FPS-vX.Y.Z -m "<一句话>"` 打在同一个提交上，推送分支与标签（`git push origin <分支>` + `git push origin FPS-vX.Y.Z`）；
5. 在 GitHub 为该标签创建 Release：标题写「FPS-vX.Y.Z：一句话主题」，正文引用 `Docs/Changelog/FPS-vX.Y.Z.md` 全文（自 2026.12.06 起所有版本默认执行，历史版本已补齐）。

## 其它文档

- [分清 `AbilityTags` 与 `ActivationOwnedTags`](Docs/Notes/GameplayTags.md)：标签体系的知识笔记，与版本无关，不随版本翻滚。
