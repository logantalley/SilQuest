#include "angband.h"
#include "cave.h"
#include "cmd-core.h"
#include "init.h"
#include "mon-predicate.h"
#include "monster.h"
#include "player-vocation.h"

void vocation_record_kill(struct player *p, const struct monster *mon,
	bool by_player, bool stats, bool chasm, int32_t experience)
{
	unsigned int old_rank;
	const struct vocation *v = p->vocation.current;
	if (!v || !by_player || stats || chasm || experience <= 0 ||
		mon->origin == ORIGIN_DROP_BREED || mon->origin == ORIGIN_DROP_SUMMON ||
		mon->origin == ORIGIN_DROP_WIZARD ||
		mon->race->level < (p->max_depth + 1) / 2)
		return;
	old_rank = vocation_rank(&p->vocation, v);
	if (vocation_victory(&p->vocation) == VOCATION_OK &&
		vocation_rank(&p->vocation, v) > old_rank)
		msg("Your %s vocation reaches rank %u.", v->name,
			vocation_rank(&p->vocation, v));
}

bool vocation_can_change(const struct player *p)
{
	int i;
	if (!cave || p->game_type != 0 ||
		(p->vocation.current && !square_isstairs(cave, p->grid) &&
		 !square_isshaft(cave, p->grid)))
		return false;
	for (i = 0; i < 8; i++) {
		struct loc grid = loc_sum(p->grid, ddgrid_ddd[i]);
		if (square_in_bounds(cave, grid)) {
			struct monster *mon = square_monster(cave, grid);
			if (mon && monster_is_visible(mon)) return false;
		}
	}
	return true;
}

void do_cmd_choose_vocation(struct command *cmd)
{
	const char *id;
	enum vocation_result result;
	if (!vocation_can_change(player)) {
		msg("Choose a safe place; changes require stairs and no visible adjacent enemies.");
		return;
	}
	if (cmd_get_arg_string(cmd, "vocation", &id) != CMD_OK) {
		msg("No vocation selected.");
		return;
	}
	if (player->vocation.current && streq(player->vocation.current->id, id)) {
		msg("You are already a %s.", player->vocation.current->name);
		return;
	}
	result = vocation_choose(&player->vocation, id);
	if (result == VOCATION_LOCKED) {
		msg("You do not meet that vocation's requirements.");
	} else if (result != VOCATION_OK) {
		msg("Unknown vocation: %s.", id);
	} else {
		player->upkeep->energy_use = z_info->move_energy;
		msg("Your vocation is now %s.", player->vocation.current->name);
	}
}
