# FPS-v0.3.1（2026.12.06）

> **本版本范围**：属性集重构（`BaseAttributeSet` 四组八属性）+ 伤害结算链路打通 + 半自动射速冷却 + HUD 玩家状态面板。属性分组为元素弹药设计铺垫（水弹回血、冲刺耗耐力、雷弹加速、火弹叠伤害倍率），元素效果本身不在本版本。

## 源码

- **属性集重构**：`FPSAttributeSet` 更名 `BaseAttributeSet`，从 Health / MoveSpeed 两组扩为 Health / Stamina / WalkSpeed / DamageMultiplier 四组八属性（各带 Max 上限）；补齐 `PreAttributeChange` 统一钳制与 `PostGameplayEffectExecute` 回写，全部属性 `REPNOTIFY_Always` 复制；`GASCharacter` 以默认子对象挂载属性集；旧资产经 `DefaultEngine.ini` 的 `ClassRedirects` 无缝迁移。（`Source/FPS/Public/AbilitySystem/AttributeSets/BaseAttributeSet.h`、`GASCharacter.cpp`）
- **伤害结算链路**：`GA_Fire_Base::FireOnce` 在权威端命中后调用 `ApplyDamageEffect` —— `WeaponData.DamagePerAmmo`（新增字段，默认 10）经 SetByCaller 写入 `Data.Damage`，TargetData 直接由 `FHitResult` 构造；目标无 ASC 时 GE 静默失败并打日志。（`GA_Fire_Base.cpp`、`WeaponData.h`）
- **半自动射速冷却**：`GA_SemiAuto` 覆写 `ActivateAbility` / `CanActivateAbility` / `GetCooldownGameplayEffect`，激活时以 `1 / FireRatePerSecond` 为 SetByCaller 时长施加冷却 GE，改走 GAS 原生 `CheckCooldown` 拦截连点；新增 native tag `Cooldown.Weapon.SemiAuto`。（`GA_SemiAuto.cpp`、`FPSTags.cpp`）
- **代码清理**：`Retical` → `Reticle` 拼写修正（材质变量、动态实例、Getter 三处，配 `PropertyRedirects` 保资产引用）；`WeaponData` 属性分类整理（`Abilities` / `GripPoints` / `Combat|Damage`）。

## 资产

- 新增：`Content/GAS/Gameplay/Ability/Fire/BP_GA_SemiAuto` / `BP_GA_FullAuto`（GA 蓝图从旧位置迁入）、`Content/GAS/Gameplay/Effect/GE_AmmoDamage` / `GE_SemiAutoCooldown`、`Content/GAS/UI/Widget/W_PlayerStates`（玩家状态面板）。
- 更新：`BP_GASCharacter`（挂属性集）、`GC_Fire_ThirdPerson`、`WBP_Overlay`（接状态面板）、`DA_Pistol` / `DA_Rifle`（伤害等字段）。
- 删除：`Content/UI/Hud/W_Healthbar`（由 `W_PlayerStates` 替代）。

## 本版本边界

- 伤害为即时 GE 直接扣血；元素弹药效果（水 / 雷 / 火）未接，仅属性就位。
- 服务器射速校验仍未做（登记在 `Docs/Design/Deferred-Decisions.md`，随伤害校验一起）。
- 冲刺消耗 Stamina、角色死亡 / 重生流程未接 —— **下一步**。
