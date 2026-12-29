/* ---------- headers */

#include "cseries/cseries.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "objects/damage_effect_definitions.h"

/* ---------- code */

real weapon_definition_get_damage_potential(long weapon_definition_index, real *rounds_per_second)
{
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon_definition_index);
	struct weapon_trigger_definition const *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.triggers, 0, struct weapon_trigger_definition);
	real damage_potential = 0.0f;

	if (rounds_per_second)
	{
		*rounds_per_second = trigger_definition->final_rate_of_fire;
	}

	if (trigger_definition->projectile.index != NONE)
	{
		struct projectile_definition const *projectile_definition = projectile_definition_get(trigger_definition->projectile.index);

		if (projectile_definition->projectile.impact_damage.index != NONE)
		{
			struct damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(projectile_definition->projectile.impact_damage.index);

			damage_potential += (damage_effect_definition->damage.damage_lower_bound + damage_effect_definition->damage.damage_upper_bound) / 2.0f;
		}

		if (projectile_definition->projectile.detonation_damage.index != NONE)
		{
			struct damage_effect_definition const *damage_effect_definition = damage_effect_definition_get(projectile_definition->projectile.detonation_damage.index);

			damage_potential += (damage_effect_definition->damage.damage_lower_bound + damage_effect_definition->damage.damage_upper_bound) / 2.0f;
		}
	}

	return damage_potential;
}
