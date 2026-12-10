# FPS-v0.3.4（2026.12.10）

> **本版本范围**：在 v0.3.3 的 PlayerState ASC 架构上，修正客户端 PlayerState / HUD 初始化时序，完成死亡检测、死亡表现与销毁重建式重生，并整理基础技能和武器技能的授予 / 移除生命周期。

## 源码

- **客户端 PlayerState 就绪通知**：`AGASPlayerController` 新增 `OnRep_PlayerState()` 与 `NotifyPlayerStateReady()`；服务器 / 单机在 `BeginPlay`、客户端在 PlayerState 复制完成后触发 `OnPlayerStateReady`，通过一次性标记避免重复创建 HUD，解决客户端 BeginPlay 时过早读取空 PlayerState 的问题。
- **死亡检测与能力入口**：`UBaseAttributeSet::PostAttributeChange` 在 `Health <= 0` 且尚未存在 `State.Dead` 时，通过 `Ability.Death` 调用 `TryActivateAbilitiesByTag`；新增 `GA_Death`，使用 ServerOnly 执行策略并以 `State.Dead` 阻止重复激活；死亡 GE 负责提供死亡状态。
- **死亡表现与服务器清理**：`AGASCharacter::OnDeadTagChanged` 仅在 `NewCount > 0` 时进入死亡流程；服务器移除旧武器技能、销毁武器并启动死亡计时，各端执行输入屏蔽、移动与胶囊碰撞关闭、Mesh 布娃娃、武器物理掉落，以及绑定 `head` 骨骼的死亡相机。
- **完整重生流程**：死亡计时结束后由 `AGASGameModeBase::RequestRespawn` 接管，执行 UnPossess / Destroy 旧 Pawn、移除死亡 GE、随机选择 `APlayerStart`、调用 `RestartPlayerAtPlayerStart` 生成并 Possess 新 Pawn；随后验证 ASC 的 AvatarActor 已切换到新 Character，应用 `GE_ResetAttributeSet` 恢复 Health / Stamina，并恢复角色输入。
- **基础技能授予修正**：`AGASPlayerState::GrantAbilities` 直接遍历 `StartAbilities`，不再以 `CurrentAbilities` 非空作为前提；Dash、Death 等玩家固有技能只在 PlayerState 初始化时由服务器授予一次，重生不移除、不重复授予。
- **武器技能按 Handle 管理**：`UCombat` 将授予与移除拆为 `GrantWeaponAbilities` / `RemoveWeaponAbilities`；装备时创建带 InputID 的 `FGameplayAbilitySpec`，通过 `Spec.SourceObject` 记录来源武器，并把 `GiveAbility` 返回的 Handle 保存到 `CurrentWeaponAbilityHandles`；死亡时按 Handle 调用 `ClearAbility`，避免旧 Fire / Aim 残留以及重生后的重复授予。
- **UI 基础类整理**：`GASUserWidget` 新增 `SetWidgetController` 和蓝图事件 `WidgetControllerSet`；`GASWidgetController` 增加 PlayerController / PlayerState / ASC / AttributeSet 引用，为后续数据与事件绑定提供基础。
- **命名与重定向**：修正 `GASUserWisget` → `GASUserWidget`、`GASGamemodeBase` → `GASGameModeBase` 及死亡相机相关属性命名，并在 `DefaultEngine.ini` 中补充对应 CoreRedirects。

## 资产

- 新增：`BP_GA_Death`、`GE_Death`、`GE_ResetAttributeSet`。
- 更新：`BP_GASCharacter`、`BP_GASGamemodeBase`、`BP_GASPlayerController`、`BP_GASPlayerState`、`W_PlayerStates`、`DA_Pistol`。
- 更新地图出生点配置，供重生流程随机选择 `APlayerStart`。

## 本版本边界

- 当前重生后血量、耐力与弹药可正常恢复。
- 武器技能 Handle 数组以“同一时间只有一把当前装备武器”为前提；尚未实现多件装备各自长期保留技能的管理结构。
- 死亡监听解绑、多客户端完整回归，以及更完整的 WidgetController 数据绑定仍需后续完善。
- 编译检查已通过 UHT；命令行正式编译被编辑器当前开启的 Live Coding 阻止，本次未关闭或重启编辑器。
- **下一步**：完善换弹系统，并增加耐力自动回复 GameplayEffect，处理冲刺消耗后的回复时机与回复速率。
