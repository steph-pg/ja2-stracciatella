#pragma once

#include <stdint.h>

enum UIMode
{
	UI_Tactical,
	UI_Map
};

enum HotkeyModifier
{
	HKMOD_None,
	HKMOD_CTRL,
	HKMOD_SHIFT,
	HKMOD_ALT,
	HKMOD_CTRL_SHIFT
};

// not SDL keycodes: mouse buttons, for modifier+click shortcuts
#define HK_LEFT_CLICK 1
#define HK_RIGHT_CLICK 3

#define gamepolicy(element) (GCM->getGamePolicy()->element)

class GamePolicy
{
public:
	/** Check if a hotkey is enabled. */
	virtual bool isHotkeyEnabled(UIMode mode, HotkeyModifier modifier, uint32_t key) const = 0;
	// this could be defaulted in C++11
	virtual ~GamePolicy() {}

	bool f_draw_item_shadow;              /**< Draw shadows from the inventory items. */

	int32_t target_fps;
	double game_durations_multiplier;
	double militia_turn_speed_factor;     // animation speed multiplier for militia acting in turn-based combat (1 - 10)

	int32_t starting_cash_easy;
	int32_t starting_cash_medium;
	int32_t starting_cash_hard;

	uint16_t squad_size;

	/* Battle */
	bool f_drop_everything;               /**< Enemy drop all equipment. */
	bool f_all_dropped_visible;           /**< All dropped equipment is visible right away. */
	double night_vision_reduction_factor; // scales the sight range lost to darkness on the surface (1 - 1.5), vanilla 1
	int8_t enemy_ammo_drop_chance;        /**< Chance that enemies drop their spare ammo (0 - 100). */

	bool multiple_interrupts;             // can interrupt more than once per turn
	bool muzzle_flashes_reveal_location;   // a muzzle flash gives the firer away to the other teams at the flash's extended sighting range, and a silencer hides the flash entirely
	bool silencer_halves_volume;          // a silencer halves the gunshot volume instead of nearly muting it
	bool realtime_sneak;                  // spotting enemies while none is on alert does not start turn-based mode; a real-time attack that starts combat costs APs

	bool allow_overwatch_interrupt;       // a player merc who already sees an enemy that does not see him gets an interrupt duel the moment that enemy spots him (the merc enters the enemy's opplist as SEEN_CURRENTLY). Independent of the enemy's alert status

	bool fixed_cost_to_shoot;    // Changes the formula for APs to shoot
	uint8_t ap_burst;                     // APs to fire a burst for a merc with 25 base APs, scaled to their actual base APs (vanilla 5)

	uint8_t ap_unjam;            // APs to try clearing a jammed gun, raising and turning included; 0 charges only the raise, as vanilla
	bool unjam_makes_no_shot;    // clearing a jam is an action of its own, the shot waits for the next order

	int8_t enemy_weapon_minimal_status;   /**< Minimal status of the enemy weapon (0 - 100). */

	int8_t gun_jam_chance_minimum;        // Minimum % chance for a gun to jam even in perfect condition (0 = vanilla, never jams above status 80)
	uint8_t ap_steal_item;                // APs to snatch an item from someone's hands, on top of walking up and standing (vanilla 10)

	bool gui_extras;                      /* graphical user interface cosmetic mod */
	bool show_enemy_equipment;            // hovering a visible enemy shows a box listing their weapon type, armour pieces and head gear
	bool show_merc_awareness;             // holding ALT over a merc tells whether the enemies in sight saw them
	bool informative_tooltips;            /* Reveal modifiers in hover boxes */
	bool extra_attachments;               // allow more item attachments options
	bool skip_sleep_explanation;          // skip annoying popups
	bool prorated_rest_after_arrival;     // mercs who arrived on foot mid-hour get only part of that hour's rest

	bool extra_mousewheel_actions;        // Extra tactical mouse wheel bindings: look cursor on wheel click, aim level on wheel scroll
	bool can_enter_turnbased;             // 'd' can start turnbased if in real-time
	bool alternative_key_map;             // Tactical: WASD scroll, Enter ends the turn, R toggles walk/run

	bool ai_better_aiming_choice;         // decide where to shoot depending on to-hit probability if random choice is being made
	bool ai_go_prone_more_often;          // especially when already facing the right direction
	bool ai_burst_at_accuracy_extremes;   // burst instead of an aimed shot when the shot is near-certain unaimed or hopeless aimed
	int8_t threshold_cth_head;            // threshold AI always take head shots, increase game difficulty
	int8_t threshold_cth_legs;            // threshold AI switch to leg shots from torso
	bool ai_better_grenade_use;           // AI throws the grenade best suited to the job, and throws them regardless of its own health

	uint8_t corpse_warning_duration;      // how long a fresh corpse keeps warning the AI of a possible ambush; 0 disables ambush avoidance entirely
	uint8_t corpse_warning_distance;      // how far from a corpse, in tiles, the AI still heeds that warning
	bool stay_on_rooftop;                 // AI on guard on rooftop are disallowed to go down
	bool enemy_shoot_unseen;              // AI may shoot at opponents it cannot see itself
	bool ai_smarter_cover_search;         // AI weighs cover against opponents who could stand up and shoot and against the tiles it has been shot at from, searches its whole radius for it, and steps behind cover it can still shoot past before opening fire or watching for an opponent (false = vanilla)
	bool avoid_light_tiles_at_night;      // at night, AI soldiers path around lit tiles the player can see
	bool ai_improved_decide_action;       // AI advances from cover to cover, steps into cover after its last shot of the turn, and weighs its wounds, the opponents in sight and a nearly downed target when choosing between shooting and cover (false = vanilla)

	bool interrupt_after_being_under_fire; // only being shot at during the turn in progress blocks a soldier's interrupts; vanilla keeps them blocked through the next turn too, since the under-fire mark is only cleared once their own turn begins. Applies to mercs and AI alike

	int8_t enemy_elite_minimum_level;     // increase challenge: minimum experience level for enemy elite soldier
	int8_t enemy_elite_maximum_level;     // maximum experience level for enemy elite soldier
	bool regular_soldier_stat_spread;     // regular army troops and regular militia roll strength, wisdom, leadership, medical and explosives from a flat floor up to their level's ceiling, instead of a narrow band just above the floor their level sets

	bool imp_load_saved_merc_by_nickname; // IMP merc is saved and can be loaded at IMP creation if has same nickname
	bool imp_load_keep_inventory;         // IMP merc gets inventory from last save game
	bool pablo_wont_steal;                // Packages not stolen
	bool sam_reinforcements_march_at_night; // the elite squad sent to retake a SAM site doesn't stop to sleep
	int8_t pablo_bribe_days;              // Days a bribe keeps Pablo from stealing, 0 = forever

	float critical_damage_head_multiplier;//Head damage multiplier. Vanilla 1.5
	float critical_damage_legs_multiplier;//Legs damage multiplier. Vanilla 0.5
	int16_t hand_to_hand_breath_loss_modifier; // % modifier to the breath a hand-to-hand hit takes away (100 = vanilla)
	int8_t chance_to_hit_minimum;         //Minimum chance to hit (0 - chance_to_hit_maximum) vanilla 1
	int8_t chance_to_hit_maximum;         //Maximum chance to hit (chance_to_hit_minimum - 100) vanilla 99

	bool burst_penalty_after_cth_cap;     // subtract the per-shot burst penalty after clamping chance-to-hit instead of before, so it is not swallowed by the cap/floor (false = vanilla)
	int8_t burst_sound_mode;              // 0 = vanilla burst recording, 1 = single shot sound per round, 2 = longest recording not exceeding the burst

	int8_t aim_bonus_per_std_ap;          // Aim bonus % for first 4 AP (aim clicks) spent
	int8_t aim_bonus_sniperscope;         // Flat bonus after at suitable range
	int8_t aim_bonus_laserscope;          // Aim bonus in the dark
	int8_t aim_bonus_bipod;               // Extra prone bonus from a bipod, in percent of the prone bonus
	int16_t sniperscope_min_distance;      // Distance beyond which the sniper scope helps
	int16_t laserscope_max_distance;       // Distance up to which the laser scope helps, 0 = unlimited
	int16_t range_penalty_silencer;        // Absolute penalty to range from silencer
	int16_t range_bonus_barrel_extender;   // Aim bonus from extender

	int16_t thrown_range_modifier;        // % modifier to the maximum range of hand-thrown items (100 = vanilla); does not affect launchers or unaerodynamic items
	int16_t carry_capacity_modifier;      // % modifier to the weight a merc can carry before their load counts as 100% (100 = vanilla)
	bool overburden_reduces_ap;           // true: vanilla, a load over 100% cuts APs directly as well as agility. false: only agility is penalized
	bool prone_random_hit_location;       // true: a bullet hitting a prone target lands on legs/torso/head (15/80/5%). false: vanilla, always the torso

	bool always_show_cursor_in_tactical;  // Always show mouse cursor during tactical view (if false, no mourse cursor is shown when moving in real-time mode, selecting a merc, etc)
	bool show_hit_chance;                 // Show chance-to-hit when pressing 'F' and next to mouse cursor when preparing an attack

	float website_loading_time_scale;     // Scales the loading time of websites on the laptop. Lower value means faster loading. Setting this to 0.0 removes the loading entirely.

	bool diagonally_interactable_doors;   // Open doors without exposing your mercs too much. Also affects switches.
	bool shot_locks_damage_contents;      // A bullet that hits a container lock may damage an item stored inside, vanilla false

	bool locksmith_kit_wear;              // botched lock picks wear the locksmith kit down until it is used up, and its status no longer affects the picking chance (false = vanilla, kits never wear out)
	bool path_through_windows;            // Soldiers can plot their path through windows, hopping them like fences

	bool thrown_knives_stay_clean;        // Thrown knives that hit someone are not turned into bloody knives

	bool show_garrison_size;              // Show the number of garrisoned enemies while mercs are in the sector

	/* IMP */
	int8_t imp_attribute_max;             // IMP character attribute maximum 0 to 100, vanilla 85
	int8_t imp_attribute_min;             // IMP character attribute minimum 0 to imp_attribute_max, vanilla 35
	int32_t imp_attribute_bonus;          // IMP character attribute unallocated bonus points, vanilla 40
	int32_t imp_attribute_zero_bonus;     // IMP character attribute points given instead of imp_attribute_min, vanilla 15
	bool imp_pick_skills_directly;        // Use the IMP_SkillTrait selection screen from JA2.5, skipping the personality quiz, vanilla falase
	uint8_t imp_max_characters;           // Number of IMP characters that can be created in one campaign, capped by the I.M.P. slots the data declares and the free profiles past the vanilla ones, vanilla 1

	/* M.E.R.C. */
	uint8_t merc_online_min_days;         // The earliest day on or after which M.E.R.C. goes online
	uint8_t merc_online_max_days;         // The latest day on or before which M.E.R.C. goes online

	/* A.I.M. */
	bool aim_offers_any_time_left;        // an AIM merc may sign elsewhere with any time left on the contract

	// Difficulty / Campaign Progress
	float progress_weight_kills;         // Weight of kill count on campaign progress
	float progress_weight_control;       // Weight of area control on campaign progress
	float progress_weight_income;        // Weight of income on campaign progress
	int8_t kills_per_point_easy;             // Kills per point for difficulty Easy
	int8_t kills_per_point_medium;             // Kills per point for difficulty Medium
	int8_t kills_per_point_hard;             // Kills per point for difficulty Hard
	int8_t progress_event_madlab_min;     // Minimum first progress to trigger event Quest Madlab
	int8_t progress_event_mike_min;       // Minimum first progress to trigger event Mike
	int8_t progress_event_iggy_min;       // Minimum first progress to trigger event Iggy

	int8_t unhired_merc_deaths_easy;       // Maximum unhired mercs KIA difficulty Easy
	int8_t unhired_merc_deaths_medium;       // Maximum unhired mercs KIA difficulty Medium
	int8_t unhired_merc_deaths_hard;       // Maximum unhired mercs KIA difficulty Hard

	uint8_t blast_penetration; // % of blast damage passing an unarmoured wall, closed door or roof (0 = vanilla)

	bool enable_stat_healing;		// Enable ability to heal stats with doctoring
	int8_t merc_repair_cap;			// Highest status mercs can repair items to (0 - 100)

	bool health_and_morale_affect_assignments; // true: injured mercs work slower on assignments and morale speeds them up or slows them down. false: vanilla, only fatigue matters
	uint16_t training_speed_modifier;     // % modifier to the training points a merc earns from practice and from being taught by a teammate (100 = vanilla, 200 = twice as fast)
	uint16_t repair_kit_wear_modifier;    // % modifier to how fast a repair assignment wears down the tool kit (100 = vanilla, 200 = twice as fast, 0 = never)
	bool skyrider_explores_sectors;       // true: Skyrider maps every sector the helicopter flies over, revealing it on the strategic map. false: vanilla, only sectors where mercs actually set foot count as explored.
	bool quest_experience_all_mercs;      // true: quest experience rewards go to every merc on the team. false: vanilla, only the squad present when the quest is closed
	uint8_t enemy_autoresolve_retreat_health_percent; // Health (in percent of maximum) below which enemy soldiers flee an autoresolve battle; 0 disables enemy retreating
	uint8_t explosives_skill_damage_bonus; // % blast damage bonus at 100 Explosives (0 = vanilla)
	bool drinks_and_drugs_rework; // true: drinking and drugs cost APs, beer restores breath, bottles can break (always when thrown) and broken ones cannot be drunk. false: vanilla
	uint8_t alcohol_ap_bonus;     // % of the current alcohol effect added as APs, never above the normal maximum (0 = vanilla)
	bool alcohol_boosts_strength; // true: being drunk raises strength as much as it lowers dexterity, up to 100. false: vanilla
	uint8_t bar_defenders_drunk_chance; // % chance each non-elite defender of a bar sector has been drinking when a battle starts there (0 = vanilla)

	uint16_t start_sector;        // Starting sector
	bool reveal_start_sector;     // Should the start sector radar map be shown at start
	bool bloodcat_lair_night_only; // true: the lair's pack is out hunting by day, so the sector is only populated at night. false: vanilla, the bloodcats are always home

	uint8_t suppression_fire_modifier; // Scales AP loss from suppression (numerator of the AP-loss formula); vanilla 6, 0 disables AP loss
	uint16_t suppression_fire_reaction_threshold; // Numerator of the stance-reaction threshold; vanilla 130, 0 = always react (1.13 behaviour), higher = more resistant
	bool show_suppression_ap_loss; // Show the APs lost to suppression above the soldier

	bool bullet_holes; // Bullets leave cosmetic holes in walls

	uint8_t explosion_fire_chance; // Chance in % that an explosion sets a tile with something flammable on fire; vanilla 0 = never

	uint8_t alcohol_crash_morale_loss; // Morale lost each time an alcohol buzz wears off, once per level of drunkenness (vanilla 10)

	bool night_goggles_need_batteries; // true: night vision goggles only work while batteries are attached to them, and every engagement fought in the dark drains those. false: vanilla, they always work

	bool skip_mine_locator; // ask about the blue flag without flashing the spotted mine first

	bool notify_red_alert; // briefly show a message when an enemy radios the first red alert in a sector under attack by the player

	uint16_t door_retry_delay; // ms between repeated attempts to kick in, crowbar or pick a lock; 0 = single attempt, as vanilla

	bool sam_launchers_destructible; // destroying all launchers of a SAM site disables it, like damaging its computer

	uint8_t sam_site_repair_days; // Days the enemy needs to repair a broken SAM site it still holds; vanilla 0 = never

	////////////////////////////////////////////////////////////
	//
	////////////////////////////////////////////////////////////
};
