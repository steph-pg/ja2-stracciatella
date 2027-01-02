#include "DefaultGamePolicy.h"
#include "Types.h"
#include "Input.h"
#include <algorithm>

DefaultGamePolicy::DefaultGamePolicy(const JsonValue& json)
{
	auto gp = json.toObject();
	extra_hotkeys = gp.getOptionalBool("extra_hotkeys", true);
	can_enter_turnbased = gp.getOptionalBool("can_enter_turnbased");
	extra_mousewheel_actions = gp.getOptionalBool("extra_mousewheel_actions", true);
	alternative_key_map = gp.getOptionalBool("alternative_key_map");

	f_draw_item_shadow = gp.getOptionalBool("draw_item_shadow", true);
	target_fps = gp.getOptionalInt("target_fps", 40);
	game_durations_multiplier = gp.getOptionalDouble("game_durations_multiplier", 1.0);
	militia_turn_speed_factor = std::clamp(gp.getOptionalDouble("militia_turn_speed_factor", 1.0), 1.0, 10.0);

	starting_cash_easy = gp.getOptionalInt("starting_cash_easy", 45000);
	starting_cash_medium = gp.getOptionalInt("starting_cash_medium", 35000);
	starting_cash_hard = gp.getOptionalInt("starting_cash_hard", 30000);

	f_drop_everything = gp.getOptionalBool("drop_everything");
	f_all_dropped_visible = gp.getOptionalBool("all_drops_visible");
	night_vision_reduction_factor = std::clamp(gp.getOptionalDouble("night_vision_reduction_factor", 1.0), 1.0, 1.5);
	enemy_ammo_drop_chance = gp.getOptionalInt("enemy_ammo_drop_chance", 50);

	multiple_interrupts = gp.getOptionalBool("multiple_interrupts");
	muzzle_flashes_reveal_location = gp.getOptionalBool("muzzle_flashes_reveal_location");
	silencer_halves_volume = gp.getOptionalBool("silencer_halves_volume");
	realtime_sneak = gp.getOptionalBool("realtime_sneak");

	allow_overwatch_interrupt = gp.getOptionalBool("allow_overwatch_interrupt");

	fixed_cost_to_shoot = gp.getOptionalBool("fixed_cost_to_shoot");
	ap_burst = gp.getOptionalUInt("ap_burst", 5);

	ap_unjam = gp.getOptionalUInt("ap_unjam", 0);
	unjam_makes_no_shot = gp.getOptionalBool("unjam_makes_no_shot");

	enemy_weapon_minimal_status = gp.getOptionalInt("enemy_weapon_minimal_status", 0);

	gun_jam_chance_minimum = gp.getOptionalInt("gun_jam_chance_minimum", 0);
	ap_steal_item = gp.getOptionalUInt("ap_steal_item", 10);

	squad_size = gp.getOptionalUInt("squad_size", 6);

	auto ai = gp["ai"].toObject();
	ai_better_aiming_choice = ai.getOptionalBool("better_aiming_choice");
	ai_go_prone_more_often = ai.getOptionalBool("go_prone_more_often");
	ai_burst_at_accuracy_extremes = ai.getOptionalBool("burst_at_accuracy_extremes");
	threshold_cth_head = ai.getOptionalInt("threshold_cth_head", 67);
	threshold_cth_legs = ai.getOptionalInt("threshold_cth_legs", 67);
	ai_better_grenade_use = ai.getOptionalBool("better_grenade_use");

	corpse_warning_duration = ai.getOptionalUInt("corpse_warning_duration", 0);
	corpse_warning_distance = ai.getOptionalUInt("corpse_warning_distance", 5);
	stay_on_rooftop = ai.getOptionalBool("stay_on_rooftop");
	enemy_shoot_unseen = ai.getOptionalBool("enemy_shoot_unseen");
	ai_smarter_cover_search = ai.getOptionalBool("smarter_cover_search");
	avoid_light_tiles_at_night = ai.getOptionalBool("avoid_light_tiles_at_night");
	ai_improved_decide_action = ai.getOptionalBool("improved_decide_action");

	interrupt_after_being_under_fire = gp.getOptionalBool("interrupt_after_being_under_fire", true);

	enemy_elite_minimum_level = gp.getOptionalInt("enemy_elite_minimum_level", 6);
	enemy_elite_maximum_level = gp.getOptionalInt("enemy_elite_maximum_level", 10);
	regular_soldier_stat_spread = gp.getOptionalBool("regular_soldier_stat_spread");

	gui_extras = gp.getOptionalBool("gui_extras", true);
	show_enemy_equipment = gp.getOptionalBool("show_enemy_equipment");
	show_merc_awareness = gp.getOptionalBool("show_merc_awareness");
	informative_tooltips = gp.getOptionalBool("informative_tooltips", false);
	extra_attachments = gp.getOptionalBool("extra_attachments");
	skip_sleep_explanation = gp.getOptionalBool("skip_sleep_explanation");
	prorated_rest_after_arrival = gp.getOptionalBool("prorated_rest_after_arrival");

	pablo_wont_steal = gp.getOptionalBool("pablo_wont_steal");
	sam_reinforcements_march_at_night = gp.getOptionalBool("sam_reinforcements_march_at_night");
	pablo_bribe_days = gp.getOptionalInt("pablo_bribe_days", 0);

	critical_damage_head_multiplier = gp.getOptionalDouble("tactical_head_damage_multiplier", 1.5);
	critical_damage_legs_multiplier = gp.getOptionalDouble("tactical_legs_damage_multiplier", 0.5);
	hand_to_hand_breath_loss_modifier = gp.getOptionalInt("hand_to_hand_breath_loss_modifier", 100);
	chance_to_hit_maximum = gp.getOptionalInt("chance_to_hit_maximum", 99);
	chance_to_hit_minimum = gp.getOptionalInt("chance_to_hit_minimum", 1);

	burst_penalty_after_cth_cap = gp.getOptionalBool("burst_penalty_after_cth_cap");
	burst_sound_mode = gp.getOptionalInt("burst_sound_mode", 0);

	aim_bonus_per_std_ap = gp.getOptionalInt("aim_bonus_per_std_ap", 10);
	aim_bonus_sniperscope = gp.getOptionalInt("aim_bonus_sniperscope", 20);
	aim_bonus_laserscope = gp.getOptionalInt("aim_bonus_laserscope", 20);
	aim_bonus_bipod = gp.getOptionalInt("aim_bonus_bipod", 50);
	sniperscope_min_distance = gp.getOptionalInt("sniperscope_min_distance", 60);
	laserscope_max_distance = gp.getOptionalInt("laserscope_max_distance", 0);
	range_penalty_silencer = gp.getOptionalInt("range_penalty_silencer", 0);
	range_bonus_barrel_extender = gp.getOptionalInt("range_bonus_barrel_extender", 100);

	thrown_range_modifier = gp.getOptionalInt("thrown_range_modifier", 100);
	carry_capacity_modifier = gp.getOptionalInt("carry_capacity_modifier", 100);
	overburden_reduces_ap = gp.getOptionalBool("overburden_reduces_ap", true);
	prone_random_hit_location = gp.getOptionalBool("prone_random_hit_location", false);

	always_show_cursor_in_tactical = gp.getOptionalBool("always_show_cursor_in_tactical", false);
	show_hit_chance = gp.getOptionalBool("show_hit_chance", false);
	website_loading_time_scale = gp.getOptionalDouble("website_loading_time_scale", 1.0);
	diagonally_interactable_doors = gp.getOptionalBool("diagonally_interactable_doors", false);
	locksmith_kit_wear = gp.getOptionalBool("locksmith_kit_wear", false);
	shot_locks_damage_contents = gp.getOptionalBool("shot_locks_damage_contents", false);
	path_through_windows = gp.getOptionalBool("path_through_windows", false);
	thrown_knives_stay_clean = gp.getOptionalBool("thrown_knives_stay_clean", false);
	show_garrison_size = gp.getOptionalBool("show_garrison_size", true);

	auto imp = gp["imp"].toObject();
	imp_load_saved_merc_by_nickname = imp.getOptionalBool("load_saved_merc_by_nickname");
	imp_load_keep_inventory = imp.getOptionalBool("load_keep_inventory");
	imp_attribute_max = imp.getOptionalInt("max_attribute_points", 85);
	imp_attribute_min = imp.getOptionalInt("min_attribute_points", 35);
	imp_attribute_zero_bonus = imp.getOptionalInt("zero_attribute_points_bonus", 15);
	imp_attribute_bonus = imp.getOptionalInt("bonus_attribute_points", 40);
	imp_pick_skills_directly = imp.getOptionalBool("pick_skills_directly");

	imp_max_characters = imp.getOptionalUInt("max_characters", 1);

	merc_online_min_days = gp.getOptionalUInt("merc_online_min_days", 1);
	merc_online_max_days = gp.getOptionalUInt("merc_online_max_days", 2);

	aim_offers_any_time_left = gp.getOptionalBool("aim_offers_any_time_left");

	auto progress = gp["progress"].toObject();
	progress_event_madlab_min = progress.getOptionalInt("event_madlab_min", 35);
	progress_event_mike_min = progress.getOptionalInt("event_mike_min", 50);
	progress_event_iggy_min = progress.getOptionalInt("event_iggy_min", 70);

	kills_per_point_easy = progress.getOptionalInt("kills_per_point_easy", 7);
	kills_per_point_medium = progress.getOptionalInt("kills_per_point_medium", 10);
	kills_per_point_hard = progress.getOptionalInt("kills_per_point_hard", 15);

	progress_weight_kills = progress.getOptionalDouble("weight_kills", 25.0);
	progress_weight_control = progress.getOptionalDouble("weight_control", 25.0);
	progress_weight_income = progress.getOptionalDouble("weight_income", 50.0);

	unhired_merc_deaths_easy = gp.getOptionalInt("unhired_merc_deaths_easy", 1);
	unhired_merc_deaths_medium = gp.getOptionalInt("unhired_merc_deaths_medium", 2);
	unhired_merc_deaths_hard = gp.getOptionalInt("unhired_merc_deaths_hard", 3);

	blast_penetration = gp.getOptionalUInt("blast_penetration", 0);

	enable_stat_healing = gp.getOptionalBool("enable_stat_healing", false);
	merc_repair_cap = std::clamp(gp.getOptionalInt("merc_repair_cap", 100), 0, 100);

	health_and_morale_affect_assignments = gp.getOptionalBool("health_and_morale_affect_assignments", false);
	training_speed_modifier = gp.getOptionalUInt("training_speed_modifier", 100);
	repair_kit_wear_modifier = gp.getOptionalUInt("repair_kit_wear_modifier", 100);
	skyrider_explores_sectors = gp.getOptionalBool("skyrider_explores_sectors", false);
	quest_experience_all_mercs = gp.getOptionalBool("quest_experience_all_mercs", true);
	enemy_autoresolve_retreat_health_percent = gp.getOptionalUInt("enemy_autoresolve_retreat_health_percent", 0);
	explosives_skill_damage_bonus = gp.getOptionalUInt("explosives_skill_damage_bonus", 0);
	drinks_and_drugs_rework = gp.getOptionalBool("drinks_and_drugs_rework", false);
	alcohol_ap_bonus = gp.getOptionalUInt("alcohol_ap_bonus", 0);
	alcohol_boosts_strength = gp.getOptionalBool("alcohol_boosts_strength", false);
	bar_defenders_drunk_chance = gp.getOptionalUInt("bar_defenders_drunk_chance", 0);

	auto campaign = gp["campaign"].toObject();
	ST::string sector_string = campaign.getOptionalString("start_sector");
	start_sector = SGPSector::FromShortString(!sector_string.empty() ? sector_string : "A9").AsByte();
	reveal_start_sector = campaign.getOptionalBool("start_sector_revealed", false);
	bloodcat_lair_night_only = campaign.getOptionalBool("bloodcat_lair_night_only", false);

	suppression_fire_modifier = gp.getOptionalUInt("suppression_fire_modifier", 6);
	suppression_fire_reaction_threshold = gp.getOptionalUInt("suppression_fire_reaction_threshold", 130);

	alcohol_crash_morale_loss = gp.getOptionalUInt("alcohol_crash_morale_loss", 10);

	night_goggles_need_batteries = gp.getOptionalBool("night_goggles_need_batteries", false);

	skip_mine_locator = gp.getOptionalBool("skip_mine_locator");

	notify_red_alert = gp.getOptionalBool("notify_red_alert");

	door_retry_delay = gp.getOptionalUInt("door_retry_delay", 0);

	sam_launchers_destructible = gp.getOptionalBool("sam_launchers_destructible");

	show_suppression_ap_loss = gp.getOptionalBool("show_suppression_ap_loss", false);

	bullet_holes = gp.getOptionalBool("bullet_holes", false);

	explosion_fire_chance = gp.getOptionalUInt("explosion_fire_chance", 0);

	sam_site_repair_days = gp.getOptionalUInt("sam_site_repair_days", 0);
}

/** Check if a hotkey is enabled. */
bool DefaultGamePolicy::isHotkeyEnabled(UIMode mode, HotkeyModifier modifier, uint32_t key) const
{
	if(mode == UI_Tactical)
	{
		if(modifier == HKMOD_None)
		{
			switch(key)
			{
				case 'j':         return extra_hotkeys;
			}
		}
		else if(modifier == HKMOD_CTRL)
		{
			switch(key)
			{
				case 'n':
				case 'q':         return extra_hotkeys;
			}
		}
		else if(modifier == HKMOD_SHIFT)
		{
			switch(key)
			{
				case SDLK_END:
				case 'j':         return extra_hotkeys;
			}
		}
		else if(modifier == HKMOD_ALT)
		{
			switch(key)
			{
				case 'r':         return extra_hotkeys;
			}
		}
		else if(modifier == HKMOD_CTRL_SHIFT)
		{
			switch(key)
			{
				case 'r':         return extra_hotkeys;
			}
		}
	}

	if(mode == UI_Map)
	{
		if(modifier == HKMOD_CTRL)
		{
			switch(key)
			{
				case 'i':         return extra_hotkeys;
				case HK_LEFT_CLICK: return extra_hotkeys; // move items to/from the sector inventory
			}
		}
		else if(modifier == HKMOD_SHIFT)
		{
			switch(key)
			{
				case ' ':         return extra_hotkeys; // SDLK_SPACE
				case HK_LEFT_CLICK:
				case HK_RIGHT_CLICK: return extra_hotkeys; // assign/unassign all militia of a type
				case 'r':
				case 's':         return extra_hotkeys;
			}
		}
	}

	return false;
}
