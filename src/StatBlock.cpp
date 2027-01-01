/*
Copyright © 2011-2012 Clint Bellanger
Copyright © 2012 Igor Paliychuk
Copyright © 2012 Stefan Beller
Copyright © 2013 Henrik Andersson
Copyright © 2012-2016 Justin Jacobs

This file is part of FLARE.

FLARE is free software: you can redistribute it and/or modify it under the terms
of the GNU General Public License as published by the Free Software Foundation,
either version 3 of the License, or (at your option) any later version.

FLARE is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
FLARE.  If not, see http://www.gnu.org/licenses/
*/

/**
 * class StatBlock
 *
 * Character stats and calculations
 */

#include "Avatar.h"
#include "CampaignManager.h"
#include "CombatText.h"
#include "EngineSettings.h"
#include "Entity.h"
#include "EntityManager.h"
#include "FileParser.h"
#include "Hazard.h"
#include "LootManager.h"
#include "MapCollision.h"
#include "MapRenderer.h"
#include "MenuPowers.h"
#include "MessageEngine.h"
#include "ModManager.h"
#include "PowerManager.h"
#include "Settings.h"
#include "SharedGameResources.h"
#include "SharedResources.h"
#include "StatBlock.h"
#include "Stats.h"
#include "UtilsMath.h"
#include "UtilsParsing.h"
#include "XPScaling.h"

#include <limits>

#include <math.h>
#ifndef M_SQRT2
#define M_SQRT2 sqrt(2.0)
#endif

const float StatBlock::DIRECTION_DELTA_X[8] =   {-1, -1, -1,  0,  1,  1,  1,  0};
const float StatBlock::DIRECTION_DELTA_Y[8] =   { 1,  0, -1, -1, -1,  0,  1,  1};
const float StatBlock::SPEED_MULTIPLIER[8] = { static_cast<float>(1.0/M_SQRT2), 1.0f, static_cast<float>(1.0/M_SQRT2), 1.0f, static_cast<float>(1.0/M_SQRT2), 1.0f, static_cast<float>(1.0/M_SQRT2), 1.0f};

size_t StatBlock::getFullStatCount() {
	return Stats::COUNT + eset->damage_types.count + eset->resource_stats.stat_count;
}

StatBlock::StatBlock()
	: statsLoaded(false)
	, alive(true)
	, corpse(false)
	, corpse_has_collision(false)
	, corpse_has_timeout(true)
	, corpse_render_below(true)
	, corpse_timer()
	, hero(false)
	, hero_ally(false)
	, enemy_ally(false)
	, npc(false)
	, humanoid(false)
	, lifeform(true)
	, permadeath(false)
	, transformed(false)
	, refresh_stats(false)
	, converted(false)
	, summoned(false)
	, summoned_power_index(0)
	, encountered(eset->combat.offscreen_enemy_encounters)
	, target_corpse(NULL) // hero only
	, target_nearest(NULL) // hero only
	, target_nearest_corpse(NULL) // hero only
	, target_nearest_dist(0) // hero only
	, target_nearest_corpse_dist(0) // hero only
	, block_power(0)
	, movement_type(MapCollision::MOVE_NORMAL)
	, facing(true)
	, name("")
	, level(0)
	, xp(0)
	, xp_scaling_table(0)
	, level_up(false)
	, check_title(false)
	, stat_points_per_level(1)
	, power_points_per_level(1)
	, starting(getFullStatCount(), 0)
	, base(getFullStatCount(), 0)
	, current(getFullStatCount(), 0)
	, per_level(getFullStatCount(), 0)
	, character_class("")
	, character_subclass("")
	, hp(0)
	, mp(0)
	, speed_default(0.1f)
	, item_base_dmg(eset->damage_types.list.size())
	, item_base_abs()
	, speed(0.1f)
	, charge_speed(0.0f)
	, transform_duration(0)
	, transform_duration_total(0)
	, manual_untransform(false)
	, transform_with_equipment(false)
	, untransform_on_hit(false)
	, effects()
	, blocking(false) // hero only
	, pos()
	, knockback_speed()
	, knockback_srcpos()
	, knockback_destpos()
	, direction(0)
	, cooldown_hit()
	, cooldown_hit_enabled(false)
	, cur_state(ENTITY_STANCE)
	, state_timer()
	, hold_state(false)
	, prevent_interrupt(false)
	, waypoints()		// enemy only
	, waypoint_timer(settings->max_frames_per_sec)	// enemy only
	, wander(false)					// enemy only
	, wander_area()		// enemy only
	, chance_pursue(0)
	, chance_flee(0) // enemy only
	, powers_list()	// hero only
	, powers_list_items()	// hero only
	, powers_passive()
	, powers_ai() // enemy only
	, melee_range(1.0f) //both
	, threat_range(0)  // enemy
	, threat_range_far(0)  // enemy
	, flee_range(0)  // enemy
	, combat_style(COMBAT_DEFAULT)//enemy
	, hero_stealth(0)
	, turn_delay(0)
	, in_combat(false)  //enemy only
	, join_combat(false)
	, cooldown()
	, activated_power(NULL) // enemy only
	, half_dead_power(false) // enemy only
	, suppress_hp(false)
	, flee_timer(settings->max_frames_per_sec) // enemy only
	, flee_cooldown_timer(settings->max_frames_per_sec) // enemy only
	, perfect_accuracy(false)
	, cooldown_los()
	, resting_hp_regen_seconds(5.f)
	, teleportation(false)
	, teleport_destination()
	, currency(0)
	, death_penalty(false)
	, defeat_status()			// enemy only
	, convert_status()		// enemy only
	, quest_loot_requires_status()	// enemy only
	, quest_loot_requires_not_status()		// enemy only
	, quest_loot_id(0)			// enemy only
	, first_defeat_loot(0)		// enemy only
	, gfx_base("male")
	, gfx_head("head_short")
	, gfx_portrait("")
	, transform_type("")
	, gfx_base_original("")
	, gfx_head_original("")
	, animations("")
	, sfx_attack()
	, sfx_step("")
	, sfx_hit()
	, sfx_die()
	, sfx_critdie()
	, sfx_block()
	, sfx_levelup("")
	, sfx_lowhp("")
	, sfx_lowhp_loop(false)
	, max_spendable_stat_points(0)
	, max_points_per_stat(0)
	, prev_maxhp(0)
	, prev_maxmp(0)
	, prev_hp(0)
	, prev_mp(0)
	, summons()
	, summoner(NULL)
	, abort_npc_interact(false)
	, layer_reference_order()
	, layer_def(8, std::vector<unsigned>())
	, animation_slots()
	, critdie_enabled(false)
	, levelup_restore_hp(true)
	, levelup_restore_mp(true)
	, ai_debuff_power(NULL)
	, ai_hit_power(NULL)
{
	primary.resize(eset->primary_stats.list.size(), 0);
	primary_starting.resize(eset->primary_stats.list.size(), 0);
	primary_additional.resize(eset->primary_stats.list.size(), 0);
	per_primary.resize(eset->primary_stats.list.size());

	for (size_t i = 0; i < per_primary.size(); ++i) {
		per_primary[i].resize(getFullStatCount(), 0);
	}

	cooldown.reset(Timer::END);

	resource_stats.resize(eset->resource_stats.list.size());
	prev_max_resource_stats.resize(eset->resource_stats.list.size());
	prev_resource_stats.resize(eset->resource_stats.list.size());

	starting[Stats::HP_MAX] = 1;
}

StatBlock::~StatBlock() {
	if(summoner != NULL && !summoner->summons.empty()) {
		std::vector<StatBlock*>::iterator parent_ref = std::find(summoner->summons.begin(), summoner->summons.end(), this);

		if(parent_ref != summoner->summons.end())
			summoner->summons.erase(parent_ref);

		summoner = NULL;
	}

	removeSummons();

	if (loot)
		loot->removeFromEnemiesDroppingLoot(this);
}

bool StatBlock::loadCoreStat(FileParser *infile) {
	// @CLASS StatBlock: Core stats|Description of engine/stats.txt, enemies/..., and npcs/...

	if (infile->key == "speed") {
		// @ATTR speed|float|Movement speed
		float fvalue = Parse::toFloat(infile->val, 0);
		speed = speed_default = fvalue / settings->max_frames_per_sec;
		return true;
	}
	else if (infile->key == "cooldown") {
		// @ATTR cooldown|duration|Cooldown between attacks in 'ms' or 's'.
		cooldown.setDuration(Parse::toDuration(infile->val));
		return true;
	}
	else if (infile->key == "cooldown_hit") {
		// @ATTR cooldown_hit|duration|Duration of cooldown after being hit in 'ms' or 's'.
		cooldown_hit.setDuration(Parse::toDuration(infile->val));
		cooldown_hit_enabled = true;
		return true;
	}
	else if (infile->key == "stat") {
		// @ATTR stat|stat_id, float : Stat ID, Value|The starting value for this stat.
		std::string stat = Parse::popFirstString(infile->val);
		float value = Parse::popFirstFloat(infile->val);
		size_t offset_index = 0;

		for (int i=0; i<Stats::COUNT; ++i) {
			if (Stats::KEY[i] == stat) {
				starting[i] = value;
				return true;
			}
		}
		offset_index += Stats::COUNT;

		for (size_t i = 0; i < eset->damage_types.list.size(); ++i) {
			if (eset->damage_types.list[i].min == stat) {
				starting[offset_index + eset->damage_types.indexToMin(i)] = value;
				return true;
			}
			else if (eset->damage_types.list[i].max == stat) {
				starting[offset_index + eset->damage_types.indexToMax(i)] = value;
				return true;
			}
			else if (eset->damage_types.list[i].resist == stat) {
				starting[offset_index + eset->damage_types.indexToResist(i)] = value;
				return true;
			}
		}
		offset_index += eset->damage_types.count;

		for (size_t i = 0; i < eset->resource_stats.list.size(); ++i) {
			for (size_t j = 0; j < EngineSettings::ResourceStats::STAT_COUNT; ++j) {
				if (eset->resource_stats.list[i].ids[j] == stat) {
					starting[offset_index + (i * EngineSettings::ResourceStats::STAT_COUNT) + j] = value;
					return true;
				}
			}
		}
	}
	else if (infile->key == "stat_per_level") {
		// @ATTR stat_per_level|stat_id, float : Stat ID, Value|The value for this stat added per level.
		std::string stat = Parse::popFirstString(infile->val);
		float value = Parse::popFirstFloat(infile->val);
		size_t offset_index = 0;

		for (int i=0; i<Stats::COUNT; i++) {
			if (Stats::KEY[i] == stat) {
				per_level[i] = value;
				return true;
			}
		}
		offset_index += Stats::COUNT;

		for (size_t i = 0; i < eset->damage_types.list.size(); ++i) {
			if (eset->damage_types.list[i].min == stat) {
				per_level[offset_index + eset->damage_types.indexToMin(i)] = value;
				return true;
			}
			else if (eset->damage_types.list[i].max == stat) {
				per_level[offset_index + eset->damage_types.indexToMax(i)] = value;
				return true;
			}
			else if (eset->damage_types.list[i].resist == stat) {
				per_level[offset_index + eset->damage_types.indexToResist(i)] = value;
				return true;
			}
		}
		offset_index += eset->damage_types.count;

		for (size_t i = 0; i < eset->resource_stats.list.size(); ++i) {
			for (size_t j = 0; j < EngineSettings::ResourceStats::STAT_COUNT; ++j) {
				if (eset->resource_stats.list[i].ids[j] == stat) {
					per_level[offset_index + (i * EngineSettings::ResourceStats::STAT_COUNT) + j] = value;
					return true;
				}
			}
		}
	}
	else if (infile->key == "stat_per_primary") {
		// @ATTR stat_per_primary|predefined_string, stat_id, float : Primary Stat, Stat ID, Value|The value for this stat added for every point allocated to this primary stat.
		std::string prim_stat = Parse::popFirstString(infile->val);
		size_t prim_stat_index = eset->primary_stats.getIndexByID(prim_stat);
		if (prim_stat_index == eset->primary_stats.list.size()) {
			infile->error("StatBlock: '%s' is not a valid primary stat.", prim_stat.c_str());
			return true;
		}

		std::string stat = Parse::popFirstString(infile->val);
		float value = Parse::popFirstFloat(infile->val);
		size_t offset_index = 0;

		for (int i=0; i<Stats::COUNT; i++) {
			if (Stats::KEY[i] == stat) {
				per_primary[prim_stat_index][i] = value;
				return true;
			}
		}
		offset_index += Stats::COUNT;

		for (size_t i = 0; i < eset->damage_types.list.size(); ++i) {
			if (eset->damage_types.list[i].min == stat) {
				per_primary[prim_stat_index][offset_index + eset->damage_types.indexToMin(i)] = value;
				return true;
			}
			else if (eset->damage_types.list[i].max == stat) {
				per_primary[prim_stat_index][offset_index + eset->damage_types.indexToMax(i)] = value;
				return true;
			}
			else if (eset->damage_types.list[i].resist == stat) {
				per_primary[prim_stat_index][offset_index + eset->damage_types.indexToResist(i)] = value;
				return true;
			}
		}
		offset_index += eset->damage_types.count;

		for (size_t i = 0; i < eset->resource_stats.list.size(); ++i) {
			for (size_t j = 0; j < EngineSettings::ResourceStats::STAT_COUNT; ++j) {
				if (eset->resource_stats.list[i].ids[j] == stat) {
					per_primary[prim_stat_index][offset_index + (i * EngineSettings::ResourceStats::STAT_COUNT) + j] = value;
					return true;
				}
			}
		}
	}
	else if (infile->key == "vulnerable") {
		// @ATTR vulnerable|predefined_string, float : Element, Value|(Deprecated in v1.12.91; use a '..._resist' value with 'stat' instead) Percentage weakness to this element.
		std::string element = Parse::popFirstString(infile->val);
		float value = (Parse::popFirstFloat(infile->val) * -1) + 100;

		infile->error("StatBlock: 'vulnerable' is deprecated. Use 'stat=%s_resist,%d' instead.", element.c_str(), value);

		for (size_t i = 0; i < eset->damage_types.list.size(); ++i) {
			if (element == eset->damage_types.list[i].id) {
				starting[Stats::COUNT + eset->damage_types.indexToResist(i)] = value;
				return true;
			}
		}
	}
	else if (infile->key == "power_filter") {
		// @ATTR power_filter|list(power_id)|Only these powers are allowed to hit this entity.
		if (powers) {
			std::string power_id = Parse::popFirstString(infile->val);
			while (!power_id.empty()) {
				PowerID test_id = powers->verifyID(Parse::toPowerID(power_id), infile, !PowerManager::ALLOW_ZERO_ID);
				if (test_id > 0) {
					power_filter.push_back(Parse::toPowerID(power_id));
				}
				power_id = Parse::popFirstString(infile->val);
			}
		}
		return true;
	}
	else if (infile->key == "categories") {
		// @ATTR categories|list(string)|Categories that this entity belongs to.
		categories.clear();
		std::string cat;
		while ((cat = Parse::popFirstString(infile->val)) != "") {
			categories.push_back(cat);
		}
		return true;
	}
	else if (infile->key == "melee_range") {
		// @ATTR melee_range|float|Determines the distance from the caster that some powers will be placed. For AI entities, it also means the minimum distance from target required to use melee powers.
		melee_range = Parse::toFloat(infile->val);
		return true;
	}

	return false;
}

/**
 * Set paths for sound effects
 */
bool StatBlock::loadSfxStat(FileParser *infile) {
	// @CLASS StatBlock: Sound effects|Description of sound effect properties in engine/stats.txt, enemies/..., and npcs/...

	if (infile->new_section && (infile->section.empty() || infile->section == "stats")) {
		sfx_attack.clear();
		sfx_hit.clear();
		sfx_die.clear();
		sfx_critdie.clear();
		sfx_block.clear();
	}

	if (infile->key == "sfx_attack") {
		// @ATTR sfx_attack|repeatable(predefined_string, filename) : Animation name, Sound file|Filename of sound effect for the specified attack animation.
		std::string anim_name = Parse::popFirstString(infile->val);
		std::string filename = Parse::popFirstString(infile->val);

		size_t found_index = sfx_attack.size();
		for (size_t i = 0; i < sfx_attack.size(); ++i) {
			if (anim_name == sfx_attack[i].first) {
				found_index = i;
				break;
			}
		}

		if (found_index == sfx_attack.size()) {
			sfx_attack.push_back(std::pair<std::string, std::vector<std::string> >());
			sfx_attack.back().first = anim_name;
			sfx_attack.back().second.push_back(filename);
		}
		else {
			if (std::find(sfx_attack[found_index].second.begin(), sfx_attack[found_index].second.end(), filename) == sfx_attack[found_index].second.end()) {
				sfx_attack[found_index].second.push_back(filename);
			}
		}

		return true;
	}
	else if (infile->key == "sfx_hit") {
		// @ATTR sfx_hit|repeatable(filename)|Filename of sound effect for being hit.
		if (std::find(sfx_hit.begin(), sfx_hit.end(), infile->val) == sfx_hit.end()) {
			sfx_hit.push_back(infile->val);
		}

		return true;
	}
	else if (infile->key == "sfx_die") {
		// @ATTR sfx_die|repeatable(filename)|Filename of sound effect for dying.
		if (std::find(sfx_die.begin(), sfx_die.end(), infile->val) == sfx_die.end()) {
			sfx_die.push_back(infile->val);
		}

		return true;
	}
	else if (infile->key == "sfx_critdie") {
		// @ATTR sfx_critdie|repeatable(filename)|Filename of sound effect for dying to a critical hit.
		if (std::find(sfx_critdie.begin(), sfx_critdie.end(), infile->val) == sfx_critdie.end()) {
			sfx_critdie.push_back(infile->val);
		}

		return true;
	}
	else if (infile->key == "sfx_block") {
		// @ATTR sfx_block|repeatable(filename)|Filename of sound effect for blocking an incoming hit.
		if (std::find(sfx_block.begin(), sfx_block.end(), infile->val) == sfx_block.end()) {
			sfx_block.push_back(infile->val);
		}

		return true;
	}
	else if (infile->key == "sfx_levelup") {
		// @ATTR sfx_levelup|filename|Filename of sound effect for leveling up.
		sfx_levelup = infile->val;

		return true;
	}
	else if (infile->key == "sfx_lowhp") {
		// @ATTR sfx_lowhp|filename, bool: Sound file, loop|Filename of sound effect for low health warning. Optionally, it can be looped.
		sfx_lowhp = Parse::popFirstString(infile->val);
		if (infile->val != "") sfx_lowhp_loop = Parse::toBool(infile->val);

		return true;
	}

	return false;
}

bool StatBlock::loadRenderLayerStat(FileParser *infile) {
	// @CLASS StatBlock: Render layers|Description of 'render_layers' section in engine/stats.txt, enemies/..., and npcs/...

	if (infile->section == "render_layers") {
		if (infile->new_section) {
			layer_def = std::vector<std::vector<unsigned> >(8, std::vector<unsigned>());
			layer_reference_order = std::vector<std::string>();
			animation_slots.clear();
		}

		if (infile->key == "layer") {
			// @ATTR render_layers.layer|direction, list(string) : Direction, Layer name(s)|Defines the layer order of slots for a given direction.
			unsigned dir = Parse::toDirection(Parse::popFirstString(infile->val));
			if (dir>7) {
				infile->error("StatBlock: Render layer direction must be in range [0,7]");
				Utils::logErrorDialog("StatBlock: Render layer direction must be in range [0,7]");
				mods->resetModConfig();
				Utils::Exit(1);
			}

			std::string layer = Parse::popFirstString(infile->val);
			while (layer != "") {
				// check if already in layer_reference:
				unsigned ref_pos;
				for (ref_pos = 0; ref_pos < layer_reference_order.size(); ++ref_pos)
					if (layer == layer_reference_order[ref_pos])
						break;
				if (ref_pos == layer_reference_order.size())
					layer_reference_order.push_back(layer);
				layer_def[dir].push_back(ref_pos);

				animation_slots[layer] = "";

				layer = Parse::popFirstString(infile->val);
			}

			// There are the positions of the items relative to layer_reference_order
			// so if layer_reference_order=main,body,head,off
			// and we got a layer=3,off,body,head,main
			// then the layer_def[3] looks like (3,1,2,0)

			return true;
		}
	}

	return false;
}

bool StatBlock::loadAnimationSlotStat(FileParser *infile) {
	// @CLASS StatBlock: Animation slots|Description of 'animation_slots' section in enemies/... and npcs/...
	if (infile->section == "animation_slots") {
		if (infile->key == "slot") {
			// @ATTR animation_slots.slot|string, filename : Slot name, Animation filename|Assigns an animation to one of the slots defined in the render_layers section.
			std::string slot_id = Parse::popFirstString(infile->val);
			std::string slot_filename = Parse::popFirstString(infile->val);

			std::map<std::string, std::string>::iterator it;
			it = animation_slots.find(slot_id);
			if (it != animation_slots.end())
				it->second = slot_filename;
			else
				infile->error("StatBlock: Slot %s does not having a matching render layer", slot_id.c_str());

			return true;
		}
	}

	return false;
}

bool StatBlock::isNPCStat(FileParser *infile) {
	if (infile->section == "npc") return true;
	else if (infile->section == "dialog") return true;
	else if (infile->section == "visual_effect") return true;

	if (infile->key == "gfx") {
		infile->error("StatBlock: Warning! 'gfx' is deprecated. Use 'animations' instead.");
		animations = infile->val;
		return true;
	}
	else if (infile->key == "direction") return true;
	else if (infile->key == "talker") return true;
	else if (infile->key == "portrait") return true;
	else if (infile->key == "vendor") return true;
	else if (infile->key == "vendor_requires_status") return true;
	else if (infile->key == "vendor_requires_not_status") return true;
	else if (infile->key == "vendor_ratio_buy" || infile->key == "vendor_ratio_sell" || infile->key == "vendor_ratio_sell_old") return true;
	else if (infile->key == "constant_stock") return true;
	else if (infile->key == "status_stock") return true;
	else if (infile->key == "random_stock") return true;
	else if (infile->key == "random_stock_count") return true;
	else if (infile->key == "vox_intro") return true;
	else if (infile->key == "craft_constant_stock") return true;
	else if (infile->key == "craft_status_stock") return true;
	else if (infile->key == "craft_random_stock") return true;
	else if (infile->key == "craft_random_stock_count") return true;
	else if (infile->key == "vendor_tab_enabled") return true;
	else if (infile->key == "vendor_gamble_buy") return true;
	else if (infile->key == "vendor_gamble_craft") return true;

	return false;
}

/**
 * load a statblock, typically for an enemy definition
 */
void StatBlock::load(const std::string& filename) {
	// @CLASS StatBlock: Enemies|Description of enemies in enemies/
	FileParser infile;
	if (!infile.open(filename, FileParser::MOD_FILE, FileParser::ERROR_NORMAL))
		return;

	bool clear_loot = true;
	bool flee_range_defined = false;

	while (infile.next()) {
		if (infile.new_section && (infile.section.empty() || infile.section == "stats")) {
			// APPENDed file
			clear_loot = true;
		}

		int num = Parse::toInt(infile.val);
		float fnum = Parse::toFloat(infile.val);
		bool valid = loadCoreStat(&infile) || loadSfxStat(&infile) || loadRenderLayerStat(&infile) || loadAnimationSlotStat(&infile) || isNPCStat(&infile);

		// @ATTR name|string|Name
		if (infile.key == "name") name = msg->get(infile.val);
		// @ATTR humanoid|bool|This creature gives human traits when transformed into, such as the ability to talk with NPCs.
		else if (infile.key == "humanoid") humanoid = Parse::toBool(infile.val);
		// @ATTR lifeform|bool|Determines whether or not this entity is referred to as a living thing, such as displaying "Dead" vs "Destroyed" when their HP is 0.
		else if (infile.key == "lifeform") lifeform = Parse::toBool(infile.val);

		// @ATTR level|int|Level
		else if (infile.key == "level") level = num;

		// enemy death rewards and events
		// @ATTR xp|int|XP awarded upon death.
		else if (infile.key == "xp") xp = num;

		else if (infile.key == "xp_scaling") {
			// @ATTR xp_scaling|filename|XP multiplier table file. See: "XPScaling".
			if (xp_scaling) {
				xp_scaling_table = xp_scaling->load(infile.val);
			}
		}

		else if (infile.key == "loot") {
			// @ATTR loot|repeatable(loot)|Possible loot that can be dropped on death.

			// loot entries format:
			// loot=[id],[percent_chance]
			// optionally allow range:
			// loot=[id],[percent_chance],[count_min],[count_max]

			if (clear_loot) {
				loot_table.clear();
				clear_loot = false;
			}

			loot_table.push_back(EventComponent());
			loot->parseLoot(infile.val, &loot_table.back(), &loot_table);
		}
		else if (infile.key == "loot_count") {
			// @ATTR loot_count|int, int : Min, Max|Sets the minimum (and optionally, the maximum) amount of loot this creature can drop. Overrides the global drop_max setting.
			loot_count.x = Parse::popFirstInt(infile.val);
			loot_count.y = Parse::popFirstInt(infile.val);
			if (loot_count.x != 0 || loot_count.y != 0) {
				loot_count.x = std::max(loot_count.x, 1);
				loot_count.y = std::max(loot_count.y, loot_count.x);
			}
		}
		// @ATTR defeat_status|status|Campaign status to set upon death.
		else if (infile.key == "defeat_status")
			camp->parseStatus(infile.val, &defeat_status);

		// @ATTR convert_status|status|Campaign status to set upon being converted to a player ally.
		else if (infile.key == "convert_status")
			camp->parseStatus(infile.val, &convert_status);

		// @ATTR first_defeat_loot|item_id|Drops this item upon first death (requires defeat_status to be set).
		else if (infile.key == "first_defeat_loot") {
			if (items)
				first_defeat_loot = items->verifyID(Parse::toItemID(infile.val), &infile, ItemManager::VERIFY_ALLOW_ZERO, !ItemManager::VERIFY_ALLOCATE);
		}
		// @ATTR quest_loot|status, status, item_id : Required status, Required not status, Item|Drops this item when campaign status is met. Can't drop at the same time as first_defeat_loot.
		else if (infile.key == "quest_loot") {
			if (items) {
				std::string req_status = Parse::popFirstString(infile.val);
				std::string req_not_status = Parse::popFirstString(infile.val);

				quest_loot_id = items->verifyID(Parse::toItemID(Parse::popFirstString(infile.val)), &infile, ItemManager::VERIFY_ALLOW_ZERO, !ItemManager::VERIFY_ALLOCATE);
				if (quest_loot_id > 0) {
					camp->parseStatus(req_status, &quest_loot_requires_status);
					camp->parseStatus(req_not_status, &quest_loot_requires_not_status);
				}
			}
		}

		// behavior stats
		// @ATTR flying|bool|Creature can move over gaps/water.
		else if (infile.key == "flying") {
			bool flying = Parse::toBool(infile.val);
			if (flying)
				movement_type = MapCollision::MOVE_FLYING;
			else
				movement_type = MapCollision::MOVE_NORMAL;
		}
		// @ATTR intangible|bool|Creature can move through walls.
		else if (infile.key == "intangible") {
			bool intangible = Parse::toBool(infile.val);
			if (intangible)
				movement_type = MapCollision::MOVE_INTANGIBLE;
			else
				movement_type = MapCollision::MOVE_NORMAL;
		}
		// @ATTR facing|bool|Creature can turn to face their target.
		else if (infile.key == "facing") facing = Parse::toBool(infile.val);

		// @ATTR waypoint_pause|duration|Duration to wait at each waypoint in 'ms' or 's'.
		else if (infile.key == "waypoint_pause") waypoint_timer.setDuration(Parse::toDuration(infile.val));

		// @ATTR turn_delay|duration|Duration it takes for this creature to turn and face their target in 'ms' or 's'.
		else if (infile.key == "turn_delay") turn_delay = Parse::toDuration(infile.val);
		// @ATTR chance_pursue|float|Percentage change that the creature will chase their target.
		else if (infile.key == "chance_pursue") chance_pursue = fnum;
		// @ATTR chance_flee|float|Percentage chance that the creature will run away from their target.
		else if (infile.key == "chance_flee") chance_flee = fnum;

		else if (infile.key == "power") {
			// @ATTR power|["melee", "ranged", "beacon", "on_hit", "on_death", "on_half_dead", "on_join_combat", "on_debuff"], power_id, float : State, Power, Chance|A power that has a chance of being triggered in a certain state.
			AIPower ai_power;

			std::string ai_type = Parse::popFirstString(infile.val);

			if (powers)
				ai_power.id = powers->verifyID(Parse::toPowerID(Parse::popFirstString(infile.val)), &infile, !PowerManager::ALLOW_ZERO_ID);

			if (ai_power.id == 0)
				continue; // verifyID() will print our error message

			ai_power.chance = Parse::popFirstFloat(infile.val);

			if (ai_type == "melee") ai_power.type = AI_POWER_MELEE;
			else if (ai_type == "ranged") ai_power.type = AI_POWER_RANGED;
			else if (ai_type == "beacon") ai_power.type = AI_POWER_BEACON;
			else if (ai_type == "on_hit") ai_power.type = AI_POWER_HIT;
			else if (ai_type == "on_death") ai_power.type = AI_POWER_DEATH;
			else if (ai_type == "on_half_dead") ai_power.type = AI_POWER_HALF_DEAD;
			else if (ai_type == "on_join_combat") ai_power.type = AI_POWER_JOIN_COMBAT;
			else if (ai_type == "on_debuff") ai_power.type = AI_POWER_DEBUFF;
			else {
				infile.error("StatBlock: '%s' is not a valid enemy power type.", ai_type.c_str());
				continue;
			}

			if (ai_power.type == AI_POWER_HALF_DEAD)
				half_dead_power = true;

			powers_ai.push_back(ai_power);
		}

		else if (infile.key == "passive_powers") {
			// @ATTR passive_powers|list(power_id)|A list of passive powers this creature has.
			if (powers) {
				powers_passive.clear();
				std::string p = Parse::popFirstString(infile.val);
				while (!p.empty()) {
					PowerID passive_id = powers->verifyID(Parse::toPowerID(p), &infile, !PowerManager::ALLOW_ZERO_ID);

					if (powers->isValid(passive_id)) {
						powers_passive.push_back(passive_id);

						// if a passive power has a post power, add it to the AI power list so we can track its cooldown
						Power* passive_power = powers->powers[passive_id];
						for (size_t i = 0; i < passive_power->chain_powers.size(); ++i) {
							ChainPower& chain_power = passive_power->chain_powers[i];
							if (chain_power.type == ChainPower::TYPE_POST) {
								AIPower passive_post_power;
								passive_post_power.type = AI_POWER_PASSIVE_POST;
								passive_post_power.id = chain_power.id;
								passive_post_power.chance = 0; // post_power chance is used instead
								powers_ai.push_back(passive_post_power);
							}
						}
					}

					p = Parse::popFirstString(infile.val);
				}
			}
		}

		// @ATTR threat_range|float, float: Engage distance, Stop distance|The first value is the radius of the area this creature will be able to start chasing the hero. The second, optional, value is the radius at which this creature will stop pursuing their target and defaults to double the first value.
		else if (infile.key == "threat_range") {
			threat_range = Parse::popFirstFloat(infile.val);

			std::string tr_far = Parse::popFirstString(infile.val);
			if (!tr_far.empty())
				threat_range_far = Parse::toFloat(tr_far);
			else
				threat_range_far = threat_range * 2;
		}
		// @ATTR flee_range|float|The radius at which this creature will start moving to a safe distance. Defaults to half of the threat_range.
		else if (infile.key == "flee_range") {
			flee_range = fnum;
			flee_range_defined = true;
		}
		// @ATTR combat_style|["default", "aggressive", "passive", "disabled"]|How the creature will enter combat. Default is within range of the hero; Aggressive is always in combat; Passive must be attacked to enter combat. If the entity should never enter combat, set this to "disabled".
		else if (infile.key == "combat_style") {
			if (infile.val == "default") combat_style = COMBAT_DEFAULT;
			else if (infile.val == "aggressive") combat_style = COMBAT_AGGRESSIVE;
			else if (infile.val == "passive") combat_style = COMBAT_PASSIVE;
			else if (infile.val == "disabled") combat_style = COMBAT_DISABLED;
			else infile.error("StatBlock: Unknown combat style '%s'", infile.val.c_str());
		}

		// @ATTR animations|filename|Filename of an animation definition.
		else if (infile.key == "animations") animations = infile.val;

		// @ATTR suppress_hp|bool|Hides the enemy HP bar for this creature.
		else if (infile.key == "suppress_hp") suppress_hp = Parse::toBool(infile.val);

		// @ATTR flee_duration|duration|The minimum amount of time that this creature will flee. They may flee longer than the specified time.
		else if (infile.key == "flee_duration") flee_timer.setDuration(Parse::toDuration(infile.val));
		// @ATTR flee_cooldown|duration|The amount of time this creature must wait before they can start fleeing again.
		else if (infile.key == "flee_cooldown") flee_cooldown_timer.setDuration(Parse::toDuration(infile.val));

		// this is only used for EnemyGroupManager
		// we check for them here so that we don't get an error saying they are invalid
		else if (infile.key == "rarity") ; // but do nothing

		// @ATTR corpse_has_collision|bool|If true, the entity will have collision after it dies. Defaults to false.
		else if (infile.key == "corpse_has_collision") corpse_has_collision = Parse::toBool(infile.val);

		// @ATTR corpse_has_timeout|bool|If true, the entity's corpse will fade out after the corpse_timeout elapses (see EngineSettings: Misc). Defaults to true.
		else if (infile.key == "corpse_has_timeout") corpse_has_timeout = Parse::toBool(infile.val);

		// @ATTR corpse_render_below|bool|If true, the entity's corpse will be rendered on the bottom-most layer. Defaults to true.
		else if (infile.key == "corpse_render_below") corpse_render_below = Parse::toBool(infile.val);

		// @ATTR cooldown_los|duration|If line-of-sight is broken for this amount of time, the entity will exit the combat state.
		else if (infile.key == "cooldown_los") cooldown_los.setDuration(Parse::toDuration(infile.val));

		// @ATTR resting_hp_regen_time|duration|When not in combat, this is how much time it will take to regenerate HP from zero to max. Default is 5 seconds. Set to 0 to disable resting HP regen.
		else if (infile.key == "resting_hp_regen_time") {
			float t = static_cast<float>(Parse::toDuration(infile.val));
			resting_hp_regen_seconds = t / settings->max_frames_per_sec;
		}

		else if (!valid) {
			infile.error("StatBlock: '%s' is not a valid key.", infile.key.c_str());
		}
	}
	infile.close();

	hp = starting[Stats::HP_MAX];
	mp = starting[Stats::MP_MAX];

	size_t resource_offset_index = Stats::COUNT + eset->damage_types.count;
	for (size_t i = 0; i < resource_stats.size(); ++i) {
		resource_stats[i] = starting[resource_offset_index + (i * EngineSettings::ResourceStats::STAT_COUNT) + EngineSettings::ResourceStats::STAT_BASE];
	}

	if (!flee_range_defined)
		flee_range = threat_range / 2;

	applyEffects();
}

/**
 * Reduce temphp first, then hp
 */
void StatBlock::takeDamage(float dmg, bool crit, int source_type) {
	hp -= effects.damageShields(dmg);
	if (hp <= 0) {
		hp = 0;

		effects.triggered_death = true;
		// TODO should effects.clearEffects() be here as well?
		// what about other things that happen in the "dead" entity states?

		if (hero) {
			cur_state = StatBlock::ENTITY_DEAD;
		}
		else {
			// enemy died; do rewards
			if (!hero_ally || converted) {
				// some creatures create special loot if we're on a quest
				if (quest_loot_requires_status.status != 0) {
					// the loot manager will check quest_loot_id
					// if set (not zero), the loot manager will 100% generate that loot.
					if (!(camp->checkStatusEx(&quest_loot_requires_status) && !camp->checkStatusEx(&quest_loot_requires_not_status))) {
						quest_loot_id = 0;
					}
				}

				// defeating some creatures (e.g. bosses) affects the story
				if (defeat_status.status != 0) {
					// some creatures drop special loot the first time they are defeated
					// this must be done in conjunction with defeat status
					// TODO this replaces quest loot! Maybe support dropping both?
					if (first_defeat_loot > 0) {
						if (!camp->checkStatusEx(&defeat_status)) {
							quest_loot_id = first_defeat_loot;
						}
					}

					camp->setStatusEx(&defeat_status);
				}

				// reward XP; adjust for party exp if necessary
				float xp_multiplier = 1;
				if (source_type == Power::SOURCE_TYPE_ALLY)
					xp_multiplier = eset->misc.party_exp_percentage / 100.0f;

				xp_multiplier *= xp_scaling->getMultiplier(this, &(pc->stats));

				camp->rewardXP(static_cast<float>(xp) * xp_multiplier, !CampaignManager::XP_SHOW_MSG);

				// drop loot
				loot->addEnemyLoot(this);
			}

			if (crit && critdie_enabled)
				cur_state = StatBlock::ENTITY_CRITDEAD;
			else
				cur_state = StatBlock::ENTITY_DEAD;

			if (!corpse_has_collision)
				mapr->collider.unblock(pos.x, pos.y);
		}

	}
}

/**
 * Recalc level and stats
 * Refill HP/MP
 * Creatures might skip these formulas.
 */
void StatBlock::recalc() {

	if (hero) {
		if (!statsLoaded) loadHeroStats();

		refresh_stats = true;

		unsigned long xp_max = eset->xp.getLevelXP(eset->xp.getMaxLevel());
		xp = std::min(xp, xp_max);

		level = eset->xp.getLevelFromXP(xp);
		if (level != 0)
			check_title = true;
	}

	if (level < 1)
		level = 1;

	applyEffects();

	if (!level_up || (level_up && (levelup_restore_hp || hp > get(Stats::HP_MAX))))
		hp = get(Stats::HP_MAX);

	if (!level_up || (level_up && (levelup_restore_mp || mp > get(Stats::MP_MAX))))
		mp = get(Stats::MP_MAX);

	for (size_t i = 0; i < resource_stats.size(); ++i) {
		float resource_max = getResourceStat(i, EngineSettings::ResourceStats::STAT_BASE);
		if (!level_up || (level_up && (eset->resource_stats.list[i].levelup_restore || resource_stats[i] > resource_max)))
			resource_stats[i] = resource_max;
	}

}

/**
 * Base damage and absorb is 0
 * Plus an optional bonus_per_[base stat]
 */
void StatBlock::calcBase() {
	// bonuses are skipped for the default level 1 of a stat
	const float lev0 = static_cast<float>(std::max(level - 1, 0));

	if (per_primary.empty()) {
		for (size_t i = 0; i < getFullStatCount(); ++i) {
			base[i] = starting[i] + (lev0 * per_level[i]);
		}
	}
	else {
		for (size_t j = 0; j < per_primary.size(); ++j) {
			const float current_primary = static_cast<float>(std::max(get_primary(j) - 1, 0));
			const std::vector<float>& per_primary_vec = per_primary[j];
			for (size_t i = 0; i < getFullStatCount(); ++i) {
				if (j==0)
					base[i] = starting[i] + (lev0 * per_level[i]);
				base[i] += (current_primary * per_primary_vec[i]);
			}
		}
	}

	// add damage from equipment and increase to minimum amounts
	for (size_t i = 0; i < eset->damage_types.list.size(); ++i) {
		base[Stats::COUNT + eset->damage_types.indexToMin(i)] += item_base_dmg[i].min;
		base[Stats::COUNT + eset->damage_types.indexToMax(i)] += item_base_dmg[i].max;
		base[Stats::COUNT + eset->damage_types.indexToMin(i)] = std::max(base[Stats::COUNT + eset->damage_types.indexToMin(i)], 0.0f);
		base[Stats::COUNT + eset->damage_types.indexToMax(i)] = std::max(base[Stats::COUNT + eset->damage_types.indexToMax(i)], base[Stats::COUNT + eset->damage_types.indexToMin(i)]);
	}

	// add absorb from equipment and increase to minimum amounts
	base[Stats::ABS_MIN] += item_base_abs.min;
	base[Stats::ABS_MAX] += item_base_abs.max;
	base[Stats::ABS_MIN] = std::max(base[Stats::ABS_MIN], 0.0f);
	base[Stats::ABS_MAX] = std::max(base[Stats::ABS_MAX], base[Stats::ABS_MIN]);
}

/**
 * Recalc derived stats from base stats + effect bonuses
 */
void StatBlock::applyEffects() {
	// preserve hp/mp states
	// max HP and MP can't drop below 1
	prev_maxhp = std::max(get(Stats::HP_MAX), 1.0f);
	prev_maxmp = std::max(get(Stats::MP_MAX), 1.0f);
	prev_hp = hp;
	prev_mp = mp;

	for (size_t i = 0; i < resource_stats.size(); ++i) {
		prev_max_resource_stats[i] = std::max(getResourceStat(i, EngineSettings::ResourceStats::STAT_BASE), 1.0f);
		prev_resource_stats[i] = resource_stats[i];
	}

	// calculate primary stats
	// refresh the character menu if there has been a change
	for (size_t i = 0; i < primary.size(); ++i) {
		if (get_primary(i) != primary[i] + effects.bonus_primary[i])
			refresh_stats = true;

		primary_additional[i] = effects.bonus_primary[i];
	}

	calcBase();

	for (size_t i = 0; i < getFullStatCount(); ++i) {
		current[i] = (base[i] + effects.bonus[i]) * effects.bonus_multiplier[i];
	}

	// max HP and MP can't drop below 1
	current[Stats::HP_MAX] = std::max(get(Stats::HP_MAX), 1.0f);
	current[Stats::MP_MAX] = std::max(get(Stats::MP_MAX), 1.0f);

	if (hp > get(Stats::HP_MAX)) hp = get(Stats::HP_MAX);
	if (mp > get(Stats::MP_MAX)) mp = get(Stats::MP_MAX);

	size_t resource_offset_index = Stats::COUNT + eset->damage_types.count;
	for (size_t i = 0; i < resource_stats.size(); ++i) {
		size_t current_index = resource_offset_index + (i * EngineSettings::ResourceStats::STAT_COUNT) + EngineSettings::ResourceStats::STAT_BASE;
		current[current_index] = std::max(getResourceStat(i, EngineSettings::ResourceStats::STAT_BASE), 1.0f);
		if (resource_stats[i] > current[current_index]) {
			resource_stats[i] = current[current_index];
		}
	}

	speed = speed_default;
}

/**
 * Process per-frame actions
 */
void StatBlock::logic() {
	alive = !(hp <= 0 && !effects.triggered_death && !effects.revive);

	// handle party buffs
	if (entitym && powers) {
		while (!party_buffs.empty()) {
			PowerID power_index = party_buffs.front();
			party_buffs.pop();
			Power *buff_power = powers->powers[power_index];

			for (size_t i=0; i < entitym->entities.size(); ++i) {
				Entity* party_member = entitym->entities[i];
				if(party_member->stats.hp > 0 &&
				   ((party_member->stats.hero_ally && hero) || (party_member->stats.enemy_ally && party_member->stats.summoner == this)) &&
				   (buff_power->buff_party_power_id == 0 || buff_power->buff_party_power_id == party_member->stats.summoned_power_index)
				) {
					powers->effect(&(party_member->stats), this, power_index, (hero ? Power::SOURCE_TYPE_HERO : Power::SOURCE_TYPE_ENEMY));
				}
			}
		}
	}

	// handle effect timers
	effects.logic();

	// apply bonuses from items/effects to base stats
	applyEffects();

	if (hero && effects.refresh_stats) {
		refresh_stats = true;
		effects.refresh_stats = false;
	}

	// preserve ratio on maxmp and maxhp changes
	if (prev_maxhp != get(Stats::HP_MAX)) {
		hp = (prev_hp / prev_maxhp) * get(Stats::HP_MAX);
	}
	if (prev_maxmp != get(Stats::MP_MAX)) {
		mp = (prev_mp / prev_maxmp) * get(Stats::MP_MAX);
	}

	for (size_t i = 0; i < resource_stats.size(); ++i) {
		float resource_stat_max = getResourceStat(i, EngineSettings::ResourceStats::STAT_BASE);
		if (prev_max_resource_stats[i] != resource_stat_max) {
			resource_stats[i] = (prev_resource_stats[i] / prev_max_resource_stats[i]) * resource_stat_max;
		}
	}

	// update timers
	cooldown_hit.tick();
	state_timer.tick();
	charge_timer.tick();
	waypoint_timer.tick();

	// handle cooldowns
	cooldown.tick(); // global cooldown
	cooldown_los.tick();

	for (size_t i=0; i<powers_ai.size(); ++i) { // NPC/enemy powerslot cooldown
		powers_ai[i].cooldown.tick();
	}

	// HP regen
	if (hp <= get(Stats::HP_MAX) && hp > 0) {
		float hp_regen_per_frame = 0;
		if (!in_combat && !hero_ally && !hero && pc->stats.alive) {
			if (resting_hp_regen_seconds > 0) {
				// enemies heal rapidly (full heal in 5 seconds) while not in combat
				hp_regen_per_frame = get(Stats::HP_MAX) / resting_hp_regen_seconds / settings->max_frames_per_sec;
			}
		}
		else {
			hp_regen_per_frame = get(Stats::HP_REGEN) / 60.f / settings->max_frames_per_sec;
		}
		hp += hp_regen_per_frame;
		hp = std::max(0.0f, std::min(hp, get(Stats::HP_MAX)));
	}

	// MP regen
	if (mp <= get(Stats::MP_MAX) && hp > 0) {
		float mp_regen_per_frame = get(Stats::MP_REGEN) / 60.f / settings->max_frames_per_sec;
		mp += mp_regen_per_frame;
		mp = std::max(0.0f, std::min(mp, get(Stats::MP_MAX)));
	}

	// resource stat regen
	for (size_t i = 0; i < resource_stats.size(); ++i) {
		float resource_stat_max = getResourceStat(i, EngineSettings::ResourceStats::STAT_BASE);
		float resource_stat_regen = getResourceStat(i, EngineSettings::ResourceStats::STAT_REGEN);

		if (resource_stats[i] <= resource_stat_max && hp > 0) {
			float regen_per_frame = resource_stat_regen / 60.f / settings->max_frames_per_sec;
			resource_stats[i] += regen_per_frame;
			resource_stats[i] = std::max(0.0f, std::min(resource_stats[i], resource_stat_max));
		}
	}

	// handle buff/debuff durations
	if (transform_duration > 0)
		transform_duration--;

	// apply damage over time (DOT)
	if (hp > 0) {
		float damage_for_text = 0;
		// apply neutral DOT
		if (effects.damage > 0) {
			float damage = effects.damage;
			damage = eset->combat.resourceRound(damage);
			takeDamage(damage, !StatBlock::TAKE_DMG_CRIT, effects.getDamageSourceType(Effect::DAMAGE));
			damage_for_text += damage;
		}
		if (effects.damage_percent > 0) {
			float damage = (get(Stats::HP_MAX) * effects.damage_percent) / 100;
			damage = eset->combat.resourceRound(damage);
			takeDamage(damage, !StatBlock::TAKE_DMG_CRIT, effects.getDamageSourceType(Effect::DAMAGE_PERCENT));
			damage_for_text += damage;
		}
		if (effects.damage > 0 || effects.damage_percent > 0) {
			comb->addFloat(damage_for_text, pos, CombatText::MSG_TAKEDMG);
		}

		// apply DOT by damage type
		// TODO different combat text color per damage type?
		for (size_t i = 0; i < effects.typed_damage.size(); ++i) {
			damage_for_text = 0;
			if (effects.typed_damage[i] > 0) {
				float damage = applyResistToDamage(i, effects.typed_damage[i]);
				damage = eset->combat.resourceRound(damage);
				takeDamage(damage, !StatBlock::TAKE_DMG_CRIT, effects.getDamageSourceType(Effect::DAMAGE));
				damage_for_text += damage;
			}
			if (effects.typed_damage_percent[i] > 0) {
				float damage = applyResistToDamage(i, (get(Stats::HP_MAX) * effects.typed_damage_percent[i]) / 100);
				damage = eset->combat.resourceRound(damage);
				takeDamage(damage, !StatBlock::TAKE_DMG_CRIT, effects.getDamageSourceType(Effect::DAMAGE_PERCENT));
				damage_for_text += damage;
			}
			if (effects.typed_damage[i] > 0 || effects.typed_damage_percent[i] > 0) {
				comb->addFloat(damage_for_text, pos, CombatText::MSG_TAKEDMG);
			}
		}
	}

	if(effects.death_sentence)
		takeDamage(get(Stats::HP_MAX), !StatBlock::TAKE_DMG_CRIT, Power::SOURCE_TYPE_NEUTRAL);

	if (effects.stun) {
		// stun stops charge attacks
		state_timer.reset(Timer::END);
		charge_timer.reset(Timer::END);
		charge_speed = 0;
	}

	// apply healing over time
	if (effects.hpot != 0) {
		float hpot = effects.hpot;
		hpot = eset->combat.resourceRound(hpot);
		if (hpot < 0)
			comb->addString(msg->getv("%s HP", Utils::floatToString(hpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_TAKEDMG);
		else
			comb->addString(msg->getv("+%s HP", Utils::floatToString(hpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_BUFF);
		hp += hpot;
		hp = std::max(0.0f, std::min(hp, get(Stats::HP_MAX)));
	}
	if (effects.hpot_percent != 0) {
		float hpot = (get(Stats::HP_MAX) * effects.hpot_percent) / 100;
		hpot = eset->combat.resourceRound(hpot);
		if (hpot < 0)
			comb->addString(msg->getv("%s HP", Utils::floatToString(hpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_TAKEDMG);
		else
			comb->addString(msg->getv("+%s HP", Utils::floatToString(hpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_BUFF);
		hp += hpot;
		hp = std::max(0.0f, std::min(hp, get(Stats::HP_MAX)));
	}
	if (effects.mpot != 0) {
		float mpot = effects.mpot;
		mpot = eset->combat.resourceRound(mpot);
		if (mpot < 0)
			comb->addString(msg->getv("%s MP", Utils::floatToString(mpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_TAKEDMG);
		else
			comb->addString(msg->getv("+%s MP", Utils::floatToString(mpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_BUFF);
		mp += mpot;
		mp = std::max(0.0f, std::min(mp, get(Stats::MP_MAX)));
	}
	if (effects.mpot_percent != 0) {
		float mpot = (get(Stats::MP_MAX) * effects.mpot_percent) / 100;
		mpot = eset->combat.resourceRound(mpot);
		if (mpot < 0)
			comb->addString(msg->getv("%s MP", Utils::floatToString(mpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_TAKEDMG);
		else
			comb->addString(msg->getv("+%s MP", Utils::floatToString(mpot, eset->number_format.combat_text).c_str()), pos, CombatText::MSG_BUFF);
		mp += mpot;
		mp = std::max(0.0f, std::min(mp, get(Stats::MP_MAX)));
	}
	for (size_t i = 0; i < resource_stats.size(); ++i) {
		if (effects.resource_ot[i] != 0) {
			float resource_max = getResourceStat(i, EngineSettings::ResourceStats::STAT_BASE);
			float resource_ot = effects.resource_ot[i];
			resource_ot = eset->combat.resourceRound(resource_ot);
			if (resource_ot < 0)
				comb->addString(Utils::floatToString(resource_ot, eset->number_format.combat_text) + " " + eset->resource_stats.list[i].text_combat_heal, pos, CombatText::MSG_TAKEDMG);
			else
				comb->addString("+" + Utils::floatToString(resource_ot, eset->number_format.combat_text) + " " + eset->resource_stats.list[i].text_combat_heal, pos, CombatText::MSG_BUFF);
			resource_stats[i] += resource_ot;

			resource_stats[i] = std::max(0.0f, std::min(resource_stats[i], resource_max));
		}
		if (effects.resource_ot_percent[i] != 0) {
			float resource_max = getResourceStat(i, EngineSettings::ResourceStats::STAT_BASE);
			float resource_ot = (resource_max * effects.resource_ot_percent[i]) / 100;
			resource_ot = eset->combat.resourceRound(resource_ot);
			if (resource_ot < 0)
				comb->addString(Utils::floatToString(resource_ot, eset->number_format.combat_text) + " " + eset->resource_stats.list[i].text_combat_heal, pos, CombatText::MSG_TAKEDMG);
			else
				comb->addString("+" + Utils::floatToString(resource_ot, eset->number_format.combat_text) + " " + eset->resource_stats.list[i].text_combat_heal, pos, CombatText::MSG_BUFF);
			resource_stats[i] += resource_ot;

			resource_stats[i] = std::max(0.0f, std::min(resource_stats[i], resource_max));
		}
	}

	if (hp == 0)
		removeSummons();

	if (effects.knockback_speed != 0) {
		float theta = Utils::calcTheta(knockback_srcpos.x, knockback_srcpos.y, knockback_destpos.x, knockback_destpos.y);
		knockback_speed.x = effects.knockback_speed * cosf(theta);
		knockback_speed.y = effects.knockback_speed * sinf(theta);

		mapr->collider.unblock(pos.x, pos.y);
		mapr->collider.move(pos.x, pos.y, knockback_speed.x, knockback_speed.y, movement_type, mapr->collider.getCollideType(hero));
		mapr->collider.block(pos.x, pos.y, hero_ally);
	}
	else if (charge_speed != 0.0f) {
		chargeMove();
	}

	// check for revive
	if (hp <= 0 && effects.revive) {
		hp = get(Stats::HP_MAX);
		alive = true;
		corpse = false;
		cur_state = ENTITY_STANCE;
	}
	else if (hp <= 0 && cur_state != ENTITY_DEAD && cur_state != ENTITY_CRITDEAD) {
		// might have died from negative HP regen, so we use takeDamage() to trigger the death state
		takeDamage(0, false, Power::SOURCE_TYPE_NEUTRAL);
	}

	// non-hero entities can have their disposition reversed
	if (!hero && effects.convert != converted) {
		converted = !converted;
		hero_ally = !hero_ally;
		if (convert_status.status != 0) {
			camp->setStatusEx(&convert_status);
		}
	}
}

bool StatBlock::canUsePower(PowerID powerid, bool allow_passive) const {
	if (!powers->isValid(powerid))
		return false;

	const Power* power = powers->powers[powerid];

	if (!alive) {
		// can't use powers when dead
		return false;
	}
	else if (!hero) {
		// AI can always use their powers
		return true;
	}
	else if (transformed) {
		// needed to unlock shapeshifter powers
		return mp >= power->requires_mp;
	}
	else if (hero && pc && !pc->allow_movement && (power->charge_speed != 0 || power->buff_teleport)) {
		// if the player can't move normally, don't allow powers that can move the player
		return false;
	}
	else {
		return (
			powers->checkPowerCost(power, this)
			&& (!power->passive || allow_passive)
			&& !power->meta_power
			&& (!effects.stun || (allow_passive && power->passive))
			&& powers->checkRequiredResourceState(power, this)
			&& (!power->requires_corpse || (target_corpse && !target_corpse->corpse_timer.isEnd()) || (target_nearest_corpse && powers->checkNearestTargeting(power, this, true) && !target_nearest_corpse->corpse_timer.isEnd()))
			&& (checkRequiredSpawns(power->requires_spawns))
			&& (menu_powers && menu_powers->meetsUsageStats(powerid))
			&& (power->type == Power::TYPE_SPAWN ? !summonLimitReached(powerid) : true)
			&& !(power->spawn_type == "untransform" && !transformed)
			&& std::includes(equip_flags.begin(), equip_flags.end(), power->requires_flags.begin(), power->requires_flags.end())
			&& (!power->buff_party || (power->buff_party && entitym && entitym->checkPartyMembers()))
			&& powers->checkRequiredItems(power, this)
		);
	}

}

void StatBlock::loadHeroStats() {
	// set the default global cooldown
	cooldown.setDuration(Parse::toDuration("66ms"));

	// Redefine numbers from config file if present
	FileParser infile;
	// @CLASS StatBlock: Hero stats|Description of engine/stats.txt
	if (infile.open("engine/stats.txt", FileParser::MOD_FILE, FileParser::ERROR_NORMAL)) {
		while (infile.next()) {
			int value = Parse::toInt(infile.val);

			bool valid = loadCoreStat(&infile) || loadRenderLayerStat(&infile);

			if (infile.key == "max_points_per_stat") {
				// @ATTR max_points_per_stat|int|Maximum points for each primary stat.
				max_points_per_stat = value;
			}
			else if (infile.key == "sfx_step") {
				// @ATTR sfx_step|string|An id for a set of step sound effects. See items/step_sounds.txt.
				sfx_step = infile.val;
			}
			else if (infile.key == "stat_points_per_level") {
				// @ATTR stat_points_per_level|int|The amount of stat points awarded each level.
				stat_points_per_level = value;
			}
			else if (infile.key == "power_points_per_level") {
				// @ATTR power_points_per_level|int|The amount of power points awarded each level.
				power_points_per_level = value;
			}
			else if (infile.key == "levelup_restore_hp") {
				// @ATTR levelup_restore_hp|bool|If true, HP will be restored on level up. Defaults to true.
				levelup_restore_hp = Parse::toBool(infile.val);
			}
			else if (infile.key == "levelup_restore_mp") {
				// @ATTR levelup_restore_mp|bool|If true, MP will be restored on level up. Defaults to true.
				levelup_restore_mp = Parse::toBool(infile.val);
			}
			else if (!valid) {
				infile.error("StatBlock: '%s' is not a valid key.", infile.key.c_str());
			}
		}
		infile.close();
	}

	if (max_points_per_stat == 0) max_points_per_stat = max_spendable_stat_points / 4 + 1;
	statsLoaded = true;

	max_spendable_stat_points = eset->xp.getMaxLevel() * stat_points_per_level;
}

void StatBlock::loadHeroSFX() {
	// load the paths to base sound effects
	FileParser infile;
	if (infile.open("engine/avatar/"+gfx_base+".txt", FileParser::MOD_FILE, FileParser::ERROR_NONE)) {
		while(infile.next()) {
			loadSfxStat(&infile);
		}
		infile.close();
	}
}

/**
 * Recursivly kill all summoned creatures
 */
void StatBlock::removeSummons() {
	for (std::vector<StatBlock*>::iterator it = summons.begin(); it != summons.end(); ++it) {
		(*it)->takeDamage((*it)->get(Stats::HP_MAX), !StatBlock::TAKE_DMG_CRIT, Power::SOURCE_TYPE_NEUTRAL);
		(*it)->removeSummons();
		(*it)->summoner = NULL;
	}

	summons.clear();
}

bool StatBlock::summonLimitReached(PowerID power_id) const {
	if (!powers->isValid(power_id))
		return true;

	//find the limit
	Power *spawn_power = powers->powers[power_id];

	int max_summons = 0;

	if (spawn_power->spawn_limit_mode == Power::SPAWN_LIMIT_MODE_FIXED) {
		max_summons = static_cast<int>(spawn_power->spawn_limit_count);
	}
	else if (spawn_power->spawn_limit_mode == Power::SPAWN_LIMIT_MODE_STAT) {
		int stat_val = 1;
		if (spawn_power->spawn_limit_stat < eset->primary_stats.list.size()) {
			stat_val = get_primary(spawn_power->spawn_limit_stat);
		}
		max_summons = static_cast<int>(spawn_power->spawn_limit_count * (static_cast<float>(stat_val) / spawn_power->spawn_limit_ratio));
	}
	else {
		// unlimited or unknown mode
		return false;
	}

	//if the power is available, there should be at least 1 allowed summon
	max_summons = std::max(max_summons, 1);


	//find out how many there are currently
	int qty_summons = 0;

	for (size_t i=0; i < summons.size(); i++) {
		if (summons[i]->summoned_power_index == power_id && summons[i]->cur_state != ENTITY_DEAD && summons[i]->cur_state != ENTITY_CRITDEAD) {
			qty_summons++;
		}
	}

	return qty_summons >= max_summons;
}

void StatBlock::updateSummonPowerIDs(PowerID old_id, PowerID new_id) {
	Power* old_pwr = powers->powers[old_id];

	if (old_pwr->spawn_type.empty())
		return;

	bool matching_spawn_types = false;
	if (new_id != 0) {
		Power* new_pwr = powers->powers[new_id];
		matching_spawn_types = (old_pwr->spawn_type == new_pwr->spawn_type);
	}

	for (size_t i = 0; i < summons.size(); ++i) {
		if (summons[i]->summoned_power_index == old_id) {
			if (matching_spawn_types) {
				summons[i]->summoned_power_index = new_id;
			}
			else {
				if (old_pwr->spawn_requires_unlocked_power) {
					summons[i]->takeDamage(summons[i]->get(Stats::HP_MAX), !StatBlock::TAKE_DMG_CRIT, Power::SOURCE_TYPE_NEUTRAL);
					summons[i]->removeSummons();
					summons[i]->summoner = NULL;
				}
			}
		}
	}

	if (!matching_spawn_types) {
		for (size_t i = summons.size(); i > 0; i--) {
			if (summons[i-1]->summoner == NULL)
				summons.erase(summons.begin() + i - 1);
		}
	}
}

void StatBlock::setWanderArea(int r) {
	wander_area.x = int(floorf(pos.x)) - r;
	wander_area.y = int(floorf(pos.y)) - r;
	wander_area.w = wander_area.h = (r*2) + 1;
}

/**
 * Returns the short version of the class string
 * For the sake of consistency with previous versions,
 * this means returning the generated subclass
 */
std::string StatBlock::getShortClass() {
	if (character_subclass == "")
		return msg->get(character_class);
	else
		return msg->get(character_subclass);
}

/**
 * Returns the long version of the class string
 * It contains both the base class and the generated subclass
 */
std::string StatBlock::getLongClass() {
	if (character_subclass == "" || character_class == character_subclass)
		return msg->get(character_class);
	else
		return msg->get(character_class) + " / " + msg->get(character_subclass);
}

void StatBlock::addXP(int amount) {
	xp += amount;

	unsigned long xp_max = eset->xp.getLevelXP(eset->xp.getMaxLevel());
	xp = std::min(xp, xp_max);
}

StatBlock::AIPower* StatBlock::getAIPower(int ai_type) {
	std::vector<size_t> possible_ids;

	for (size_t i=0; i<powers_ai.size(); ++i) {
		if (ai_type != powers_ai[i].type)
			continue;

		if (!Math::percentChanceF(powers_ai[i].chance))
			continue;

		if (!powers_ai[i].cooldown.isEnd())
			continue;

		if (powers->powers[powers_ai[i].id]->type == Power::TYPE_SPAWN) {
			if (summonLimitReached(powers_ai[i].id))
				continue;
		}

		if (!checkRequiredSpawns(powers->powers[powers_ai[i].id]->requires_spawns))
			continue;

		possible_ids.push_back(i);
	}

	if (!possible_ids.empty()) {
		size_t index = static_cast<size_t>(rand()) % possible_ids.size();
		return &powers_ai[possible_ids[index]];
	}

	return NULL;
}

bool StatBlock::checkRequiredSpawns(int req_amount) const {
	if (req_amount <= 0)
		return true;

	int live_summon_count = 0;
	for (size_t j=0; j<summons.size(); ++j) {
		if (summons[j]->hp > 0) {
			++live_summon_count;
		}
	}

	if (live_summon_count < req_amount)
		return false;

	return true;
}

int StatBlock::getPowerCooldown(PowerID power_id) {
	if (hero) {
		return pc->power_cooldown_timers[power_id]->getDuration();
	}
	else {
		for (size_t i = 0; i < powers_ai.size(); ++i) {
			if (power_id == powers_ai[i].id)
				return powers_ai[i].cooldown.getDuration();
		}
	}

	return 0;
}

void StatBlock::setPowerCooldown(PowerID power_id, int power_cooldown) {
	if (hero) {
		pc->power_cooldown_timers[power_id]->setDuration(power_cooldown);
	}
	else {
		for (size_t i = 0; i < powers_ai.size(); ++i) {
			if (power_id == powers_ai[i].id) {
				powers_ai[i].cooldown.setDuration(power_cooldown);
				break;
			}
		}
	}
}

float StatBlock::getDamageMin(size_t dmg_type) const {
	return current[Stats::COUNT + eset->damage_types.indexToMin(dmg_type)];
}

float StatBlock::getDamageMax(size_t dmg_type) const {
	return std::max(current[Stats::COUNT + eset->damage_types.indexToMin(dmg_type)], current[Stats::COUNT + eset->damage_types.indexToMax(dmg_type)]);
}

float StatBlock::getDamageResist(size_t dmg_type) const {
	return current[Stats::COUNT + eset->damage_types.indexToResist(dmg_type)];
}

float StatBlock::getResourceStat(size_t resource_index, size_t field_offset) const {
	size_t offset_index = Stats::COUNT + eset->damage_types.count;
	return current[offset_index + (resource_index*4) + field_offset];
}

float StatBlock::applyResistToDamage(size_t dmg_type, float damage) {
	float resist = getDamageResist(dmg_type);
	float damage_out = damage;

	// resist values < 0 are weakness, and are unaffected by min/max resist setting
	if (resist >= 0) {
		if (resist < eset->combat.min_resist)
			resist = eset->combat.min_resist;
		if (resist > eset->combat.max_resist)
			resist = eset->combat.max_resist;
	}

	return (damage_out * (100-resist)) / 100;
}

void StatBlock::checkGFXPaths() {
	// try fallbacks if unable to find gfx_base
	if (mods->list("animations/avatar/" + gfx_base, !ModManager::LIST_FULL_PATHS).empty()) {
		gfx_base_original = gfx_base;

		if (gfx_base.substr(0, 6) == "female")
			gfx_base = "female";
		else
			gfx_base = "male";
	}

	// try fallback if unable to find gfx_head
	if (mods->locate("animations/avatar/" + gfx_base + "/" + gfx_head + ".txt").empty()) {
		if (!mods->locate("animations/avatar/" + gfx_base + "/head_short.txt").empty()) {
			gfx_head_original = gfx_head;
			gfx_head = "head_short";
		}
	}
}

void StatBlock::chargeMove() {
	float tmp_speed = charge_speed * SPEED_MULTIPLIER[direction];
	float dx = tmp_speed * DIRECTION_DELTA_X[direction];
	float dy = tmp_speed * DIRECTION_DELTA_Y[direction];

	mapr->collider.unblock(pos.x, pos.y);
	mapr->collider.move(pos.x, pos.y, dx, dy, movement_type, mapr->collider.getCollideType(hero));
	mapr->collider.block(pos.x, pos.y, hero_ally);
}
