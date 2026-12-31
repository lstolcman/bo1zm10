#include clientscripts\_utility;

weapon_box_callback(localClientNum, set, newEnt)
{
	if(localClientNum != 0)
	{
		return;
	}
	
	if(set)
	{
		self thread weapon_floats_up();
	}
	else
	{
		self notify("end_float");
		
		cleanup_weapon_models();
	}
}

cleanup_weapon_models()
{
	if(IsDefined(self.weapon_models))
	{
		players = getlocalplayers();
		for( index = 0; index < players.size; index++)
		{
			if(IsDefined(self.weapon_models[index]))
			{
				self.weapon_models[index].dw Delete();
				self.weapon_models[index] Delete();
			}
		}
		self.weapon_models = undefined;
	}
}

weapon_is_dual_wield(name)
{
	switch(name)
	{
		case  "cz75dw_zm":
		case  "cz75dw_upgraded_zm":
		case  "m1911_upgraded_zm":
		case  "hs10_upgraded_zm":
		case  "pm63_upgraded_zm":
		case  "microwavegundw_zm":
		case  "microwavegundw_upgraded_zm":
			return true;
		default:
			return false;
	}
}

get_left_hand_weapon_model_name( name )
{
	switch ( name )
	{
		case  "microwavegundw_zm":
			return GetWeaponModel( "microwavegunlh_zm" );
		case  "microwavegundw_upgraded_zm":
			return GetWeaponModel( "microwavegundwlh_upgraded_zm" );
		default:
			return GetWeaponModel( name );
	}
}

// MYSTERYBOX MOD - not part of the original game. Loaded only by mods (mods/mysterybox); the base game never calls it.
// The server (maps/_zombiemode_weapons.gsc in this mod) chooses the final weighted gun once and spawns its model
// immediately when the box opens. The client no longer cycles random weapon models or plays a float-up rise, so the
// final server model is visible at once to the buyer and every other client. If an older server still sets the box
// random client flag, weapon_floats_up simply cleans up any client models and returns without hiding the server model.
weapon_floats_up()
{
	self endon("end_float");

	cleanup_weapon_models();
}

is_weapon_included( weapon_name )
{
	if ( !IsDefined( level._included_weapons ) )
	{
		return false;
	}

	for ( i = 0; i < level._included_weapons.size; i++ )
	{
		if ( weapon_name == level._included_weapons[i] )
		{
			return true;
		}
	}

	return false;
}


include_weapon( weapon, display_in_box, func )
{
	if ( !IsDefined( level._included_weapons ) )
	{
		level._included_weapons = [];
	}

	level._included_weapons[level._included_weapons.size] = weapon;

	if ( !IsDefined( level._display_box_weapons ) )
	{
		level._display_box_weapons = [];
	}

	if ( !IsDefined( display_in_box ) )
	{
		display_in_box = true;
	}

	if ( !display_in_box )
	{
		return;
	}

	level._display_box_weapons[level._display_box_weapons.size] = weapon;
}

treasure_chest_ChooseRandomWeapon()
{
	if ( !IsDefined(level._display_box_weapons))
	{
		level._display_box_weapons = array( "python_zm", "g11_lps_zm", "famas_zm" );
	}
	
	return level._display_box_weapons[RandomInt( level._display_box_weapons.size )];
}