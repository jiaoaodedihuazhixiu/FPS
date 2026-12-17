// Copyright Druid Mechanics

#include "Tags/FPSTags.h"

/*
 * 三条硬规则：
 *   1. UE_DEFINE_GAMEPLAY_TAG 只能写在 .cpp 里（宏内部有 static_assert 检查文件扩展名）。
 *      要在别的文件里用，就在 .h 里 UE_DECLARE_GAMEPLAY_TAG_EXTERN，在 .cpp 里 UE_DEFINE_GAMEPLAY_TAG。
 *   2. 第三个参数是编辑器里显示的开发者注释，会走 TEXT()，保持 ASCII。
 *   3. tag 字符串一旦发布就别改 —— 它是存档、网络、蓝图资产引用的身份。
 */
namespace FPSTags
{
	// ------------------------------------------------------------------ 能力身份
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Weapon_Fire,    "Ability.Weapon.Fire",      "Fire weapon ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Weapon_Aim,     "Ability.Weapon.Aim",       "Aim down sights");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Weapon_Reload,     "Ability.Weapon.Reload",       "Change Mags");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Weapon_Cycle,     "Ability.Weapon.Cycle",       "Change Weapon");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Movement_Dash,  "Ability.Movement.Dash",    "Dash");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Heal,           "Ability.Heal",             "Heal");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_SpawnBlock,     "Ability.SpawnBlock",       "Spawn block");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Death,		   "Ability.Death",			   "Death");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Recovering_Stamina,		   "Ability.Recovering.Stamina",  "Recover Stamina");

	// ------------------------------------------------------------------ 状态
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Firing,    "State.Firing",    "Owner is currently firing");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Aiming,    "State.Aiming",    "Owner is aiming");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dashing,   "State.Dashing",   "Owner is dashing");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Cycling,   "State.Cycling",   "Owner is cycling");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Reloading, "State.Reloading", "Owner is reloading");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead,      "State.Dead",      "Owner is dead");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Recovering_Stamina,		   "State.Recovering.Stamina",	"Owner is Recover Stamina");


	// ------------------------------------------------------------------ 事件
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Weapon_Fire,    "Event.Weapon.Fire",    "Fire montage notify");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Weapon_DryFire, "Event.Weapon.DryFire", "Out of ammo, dry fire notify");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Weapon_Reload,  "Event.Weapon.Reload",  "Reload finished notify");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Weapon_Cycle,   "Event.Weapon.Cycle",   "Cycle activation event carrying direction in EventMagnitude");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Movement_Dash,  "Event.Movement.Dash",  "Dash activation event carrying direction payload");

	// ------------------------------------------------------------------ SetByCaller
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage,   "Data.Damage",   "Damage amount for SetByCaller");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_AmmoCost, "Data.AmmoCost", "Ammo cost for SetByCaller");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Cost_Dash, "Data.Cost.Dash", "Dasg cost for SetByCaller");

	// ------------------------------------------------------------------ 冷却
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Dash,       "Cooldown.Dash",       "Dash cooldown");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Heal,       "Cooldown.Heal",       "Heal cooldown");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_SpawnBlock, "Cooldown.SpawnBlock", "Spawn block cooldown");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_SemiAuto,   "Cooldown.Weapon.SemiAuto", "Semi-auto fire cooldown");

	// ------------------------------------------------------------------ GameplayCue
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Fire_ThirdPerson, "GameplayCue.Fire.ThirdPerson", "Third person fire montage on all clients");
}
