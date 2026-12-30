#include maps\_utility;
#include common_scripts\utility;

// WALLNAME MOD - not part of the original game. Loaded only by mods (mods/wallname); the base game never calls it.
// Retail _zombiemode_weapons.gsc uses the per-weapon localized hint ("Hold F to buy M14 [Cost: 600]") until the first
// successful buy or ammo refill on a wall buy. weapon_set_first_time_hint() then switches that trigger to the generic
// ZOMBIE_WEAPONCOSTAMMO[_UPGRADE] string ("Hold F Weapon [600], Ammo [300]"), which has no weapon-name slot, and
// first_time_triggered is shared by every player on the trigger. This mod watches the wall-buy triggers and, once
// stock flips one to the generic hint, sets the same costs with the localized gun name inserted. The name comes from
// the engine builtin bo1_weapon_display_name(weapon) (src/game_mp/g_scr_main_mp.cpp); no gun-name table lives here.
// Dvar wallname 0/1 (default on when loaded) turns the rewrite off/on while playing.
// Log: wallname: hook, wallname: triggers, wallname: hint ..., wallname: stock ...

main()
{
	if ( GetDvar( #"wallname" ) == "" )
	{
		SetDvar( "wallname", "1" );
	}
	if ( IsDefined( level.wallname_started ) )
	{
		return;
	}
	level.wallname_started = true;
	LogPrint( "wallname: hook t=" + GetTime() + "\n" );
	level thread wallname_watch();
}

wallname_watch()
{
	triggers = [];
	logged_triggers = -1;
	for ( ;; )
	{
		wait( 0.2 );
		if ( triggers.size == 0 )
		{
			triggers = GetEntArray( "weapon_upgrade", "targetname" );
		}
		if ( triggers.size != logged_triggers )
		{
			logged_triggers = triggers.size;
			LogPrint( "wallname: triggers " + triggers.size + " t=" + GetTime() + "\n" );
		}
		if ( triggers.size == 0 || !IsDefined( level.zombie_weapons ) )
		{
			continue;
		}
		on = GetDvarInt( #"wallname" ) != 0;
		for ( i = 0; i < triggers.size; i++ )
		{
			trig = triggers[i];
			if ( !IsDefined( trig ) || !IsDefined( trig.zombie_weapon_upgrade ) )
			{
				continue;
			}
			if ( !IsDefined( trig.first_time_triggered ) || !trig.first_time_triggered )
			{
				continue;
			}
			weapon = trig.zombie_weapon_upgrade;
			if ( !IsDefined( level.zombie_weapons[weapon] ) )
			{
				continue;
			}
			if ( WeaponType( weapon ) == "grenade" )
			{
				continue; // stock leaves grenade hint strings on the per-weapon text (weapon_spawn_think skips weapon_set_first_time_hint)
			}
			active = IsDefined( trig.wallname_done ) && trig.wallname_done;
			if ( !on )
			{
				if ( active )
				{
					if ( IsDefined( level.has_pack_a_punch ) && !level.has_pack_a_punch )
					{
						trig SetHintString( &"ZOMBIE_WEAPONCOSTAMMO", level.zombie_weapons[weapon].cost, level.zombie_weapons[weapon].ammo_cost );
					}
					else
					{
						trig SetHintString( &"ZOMBIE_WEAPONCOSTAMMO_UPGRADE", level.zombie_weapons[weapon].cost, level.zombie_weapons[weapon].ammo_cost );
					}
					trig.wallname_done = false;
					LogPrint( "wallname: stock weapon=" + weapon + " t=" + GetTime() + "\n" );
				}
				continue;
			}
			if ( active )
			{
				continue;
			}
			display = bo1_weapon_display_name( weapon );
			if ( !IsDefined( display ) || display == "" )
			{
				LogPrint( "wallname: no display name weapon=" + weapon + "\n" );
				continue;
			}
			cost = level.zombie_weapons[weapon].cost;
			ammo_cost = level.zombie_weapons[weapon].ammo_cost;
			// Same branch as retail weapon_set_first_time_hint: only an explicit has_pack_a_punch false uses the plain string.
			pap = 1;
			if ( IsDefined( level.has_pack_a_punch ) && !level.has_pack_a_punch )
			{
				pap = 0;
			}
			hint = "Hold ^3[{+activate}]^7 " + display + " Weapon [" + cost + "], Ammo [" + ammo_cost + "]";
			if ( pap )
			{
				hint += "\n             Upgraded Ammo [4500]";
			}
			trig SetHintString( hint );
			trig.wallname_done = true;
			LogPrint( "wallname: hint weapon=" + weapon + " name=" + display + " cost=" + cost + " ammo=" + ammo_cost + " pap=" + pap + " hint=" + hint + " t=" + GetTime() + "\n" );
		}
	}
}
