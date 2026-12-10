/* game/basic.c */

#include "unit-test.h"
#include "unit-test-data.h"
#include "test-utils.h"

#include <stdio.h>
#include "cave.h"
#include "cmd-core.h"
#include "datafile.h"
#include "game-event.h"
#include "game-world.h"
#include "generate.h"
#include "init.h"
#include "mon-make.h"
#include "mon-util.h"
#include "savefile.h"
#include "player.h"
#include "player-birth.h"
#include "player-timed.h"
#include "z-util.h"

static void event_message(game_event_type type, game_event_data *data, void *user) {
	printf("Message: %s\n", data->message.msg);
}

static void println(const char *str) {
	printf("%s\n", str);
}

static int choose_direction(struct chunk *c, struct player *p) {
	int dir = 0;

	while (1) {
		struct loc grid;

		if (dir >= 9) {
			return -1;
		}
		grid.x = p->grid.x + ddx_ddd[dir];
		grid.y = p->grid.y + ddy_ddd[dir];
		if (square_isempty(c, grid)) {
			return ddd[dir];
		}
		++dir;
	}
}

static int reverse_direction(int dir) {
	int rdir[10] = { 5, 9, 8, 7, 6, 5, 4, 3, 2, 1 };

	return (dir >= 0 && dir <= 9) ? rdir[dir] : -1;
}

static void reset_before_load(void) {
	play_again = true;
	if (cave) wipe_mon_list(cave, player);
	cleanup_angband();
	init_angband();
	play_again = false;
}

int setup_tests(void **state) {
	/* Register a basic error handler */
	plog_aux = println;

	/* Register some display functions */
	event_add_handler(EVENT_MESSAGE, event_message, NULL);
	event_add_handler(EVENT_INITSTATUS, event_message, NULL);

	/* Init the game */
	set_file_paths();
	init_angband();
#ifdef UNIX
	/* Necessary for creating the randart file. */
	create_needed_dirs();
#endif

	return 0;
}

int teardown_tests(void *state) {
	file_delete("Test1");
	file_delete("TestLegacy");
	file_delete("TestVocation");
	file_delete("TestBad");
	if (cave) wipe_mon_list(cave, player);
	cleanup_angband();
	return 0;
}

static uint32_t get_u32(const unsigned char *p) {
	return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
		(uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put_u32(unsigned char *p, uint32_t v) {
	p[0] = v;
	p[1] = v >> 8;
	p[2] = v >> 16;
	p[3] = v >> 24;
}

static unsigned char *read_test_file(const char *name, size_t *size) {
	FILE *f = fopen(name, "rb");
	unsigned char *data;
	long length;
	if (!f) return NULL;
	if (fseek(f, 0, SEEK_END) || (length = ftell(f)) < 0 ||
		fseek(f, 0, SEEK_SET)) {
		fclose(f);
		return NULL;
	}
	data = mem_alloc((size_t)length);
	if (fread(data, 1, (size_t)length, f) != (size_t)length) {
		mem_free(data);
		fclose(f);
		return NULL;
	}
	fclose(f);
	*size = (size_t)length;
	return data;
}

static bool write_test_file(const char *name, const unsigned char *data,
	size_t size) {
	FILE *f = fopen(name, "wb");
	bool success;
	if (!f) return false;
	success = fwrite(data, 1, size, f) == size;
	if (fclose(f)) success = false;
	return success;
}

static size_t player_block(const unsigned char *data, size_t size) {
	size_t pos = 8;
	while (pos + 28 <= size) {
		uint32_t n = get_u32(data + pos + 20);
		size_t padded = ((size_t)n + 3) & ~(size_t)3;
		if (padded > size - pos - 28) return 0;
		if (!memcmp(data + pos, "player\0", 7)) return pos;
		pos += 28 + padded;
	}
	return 0;
}

static bool make_legacy_save(void) {
	size_t size, pos, old_padded, new_padded;
	uint32_t n;
	unsigned char *data = read_test_file("Test1", &size);
	bool success;
	if (!data) return false;
	pos = player_block(data, size);
	if (!pos || (n = get_u32(data + pos + 20)) < 9 ||
		memcmp(data + pos + 28 + n - 9, "\0\0\0\0\0\0\0\0\0", 9)) {
		mem_free(data);
		return false;
	}
	old_padded = ((size_t)n + 3) & ~(size_t)3;
	n -= 9;
	new_padded = ((size_t)n + 3) & ~(size_t)3;
	put_u32(data + pos + 16, 1);
	put_u32(data + pos + 20, n);
	memmove(data + pos + 28 + new_padded, data + pos + 28 + old_padded,
		size - pos - 28 - old_padded);
	size -= old_padded - new_padded;
	success = write_test_file("TestLegacy", data, size);
	mem_free(data);
	return success;
}

static bool corrupt_save(const char *from, const char *to, int occurrence) {
	size_t size, pos, len = strlen(from) + 1;
	unsigned char *data = read_test_file("TestVocation", &size);
	bool success = false;
	if (!data || strlen(to) + 1 != len) {
		mem_free(data);
		return false;
	}
	for (pos = 0; pos + len <= size; pos++) {
		if (!memcmp(data + pos, from, len) && !--occurrence) {
			memcpy(data + pos, to, len);
			success = write_test_file("TestBad", data, size);
			break;
		}
	}
	mem_free(data);
	return success;
}

static bool truncate_vocation_data(void) {
	size_t size, pos;
	uint32_t n;
	unsigned char *data = read_test_file("TestVocation", &size);
	bool success = false;
	if (!data) return false;
	pos = player_block(data, size);
	if (pos && (n = get_u32(data + pos + 20)) > 0) {
		put_u32(data + pos + 20, n - 1);
		success = write_test_file("TestBad", data, size);
	}
	mem_free(data);
	return success;
}

static bool change_player_version(void) {
	size_t size, pos;
	unsigned char *data = read_test_file("TestVocation", &size);
	bool success = false;
	if (!data) return false;
	pos = player_block(data, size);
	if (pos) {
		put_u32(data + pos + 16, 99);
		success = write_test_file("TestBad", data, size);
	}
	mem_free(data);
	return success;
}

static bool load_test_vocations(bool changed) {
	struct parser *p = vocation_parser.init();
	if (parser_parse(p, "vocation:fixture-a:First") ||
		parser_parse(p, "rank:0") ||
		parser_parse(p, changed ? "learn:skill-new" : "learn:skill-one") ||
		parser_parse(p, "rank:2") ||
		(changed && (parser_parse(p, "rank:100") ||
			parser_parse(p, "learn:skill-one"))) ||
		parser_parse(p, "vocation:fixture-b:Second") ||
		parser_parse(p, "requires:fixture-a:2") ||
		parser_parse(p, "rank:0") ||
		parser_parse(p, "learn:skill-two"))
		return false;
	return vocation_parser.finish(p) == 0;
}

static int test_newgame(void *state) {

	/* Try making a new game */
	eq(player_make_simple(NULL, NULL, NULL, "Tester"), true);

	eq(player->is_dead, false);
	prepare_next_level(player);
	on_new_level();
	notnull(cave);
	eq(player->chp, player->mhp);
	eq(player->timed[TMD_FOOD], PY_FOOD_FULL - 1);

	/* Should be all set up to save properly now */
	eq(savefile_save("Test1"), true);

	/* Make sure it saved properly */
	eq(file_exists("Test1"), true);
	require(make_legacy_save());

	ok;
}

static int test_legacy_vocation(void *state) {
	reset_before_load();
	require(load_test_vocations(false));
	eq(vocation_choose(&player->vocation, "fixture-a"), VOCATION_OK);
	eq(savefile_load("TestLegacy", false), true);
	null(player->vocation.current);
	null(player->vocation.progress);
	null(player->vocation.learned);
	ok;
}

static int test_vocation_roundtrip(void *state) {
	struct vocation_progress *progress;
	reset_before_load();
	require(load_test_vocations(false));
	eq(savefile_load("Test1", false), true);
	eq(vocation_choose(&player->vocation, "fixture-a"), VOCATION_OK);
	eq(vocation_victory(&player->vocation), VOCATION_OK);
	eq(vocation_victory(&player->vocation), VOCATION_OK);
	eq(vocation_choose(&player->vocation, "fixture-b"), VOCATION_OK);
	require(savefile_save("TestVocation"));

	reset_before_load();
	require(load_test_vocations(true));
	require(savefile_load("TestVocation", false));
	ptreq(player->vocation.current, vocation_lookup("fixture-b"));
	eq(vocation_rank(&player->vocation, vocation_lookup("fixture-a")), 2);
	eq(vocation_rank(&player->vocation, vocation_lookup("fixture-b")), 1);
	require(vocation_has_skill(&player->vocation, "skill-one"));
	require(vocation_has_skill(&player->vocation, "skill-two"));
	require(!vocation_has_skill(&player->vocation, "skill-new"));
	eq(vocation_choose(&player->vocation, "fixture-a"), VOCATION_OK);
	require(vocation_has_skill(&player->vocation, "skill-two"));
	eq(vocation_victory(&player->vocation), VOCATION_OK);
	for (progress = player->vocation.progress; progress; progress = progress->next)
		if (progress->vocation == vocation_lookup("fixture-a")) break;
	notnull(progress);
	eq(progress->victories, 3);
	ok;
}

static int test_bad_vocation_saves(void *state) {
	require(corrupt_save("fixture-b", "fixture-x", 1));
	reset_before_load();
	require(load_test_vocations(false));
	require(!savefile_load("TestBad", false));
	null(player->vocation.current);
	null(player->vocation.progress);
	null(player->vocation.learned);

	require(corrupt_save("fixture-b", "fixture-a", 2));
	reset_before_load();
	require(load_test_vocations(false));
	require(!savefile_load("TestBad", false));
	null(player->vocation.progress);

	require(corrupt_save("skill-two", "skill-one", 1));
	reset_before_load();
	require(load_test_vocations(false));
	require(!savefile_load("TestBad", false));
	null(player->vocation.learned);

	require(truncate_vocation_data());
	reset_before_load();
	require(load_test_vocations(false));
	require(!savefile_load("TestBad", false));
	null(player->vocation.progress);

	require(change_player_version());
	reset_before_load();
	require(load_test_vocations(false));
	require(!savefile_load("TestBad", false));
	ok;
}

static int test_vocation_in_game(void *state) {
	const struct vocation *warrior, *fighter;
	struct monster *mon;
	struct loc grid;
	int d, i;

	reset_before_load();
	require(savefile_load("Test1", false));
	warrior = vocation_lookup("dq7-warrior");
	fighter = vocation_lookup("dq7-fighter");
	notnull(warrior);
	notnull(fighter);
	for (i = 0; i < 8; i++) {
		grid = loc_sum(player->grid, ddgrid_ddd[i]);
		if (square_in_bounds(cave, grid) && square_monster(cave, grid))
			delete_monster(cave, grid);
	}
	d = choose_direction(cave, player);
	require(d >= 0);
	grid = loc(player->grid.x + ddx[d], player->grid.y + ddy[d]);
	square_set_feat(cave, player->grid, FEAT_FLOOR);
	require(vocation_can_change(player));
	player->upkeep->energy_use = 0;
	eq(cmdq_push(CMD_CHOOSE_VOCATION), 0);
	cmd_set_arg_string(cmdq_peek(), "vocation", warrior->id);
	cmdq_execute(CTX_GAME);
	ptreq(player->vocation.current, warrior);
	eq(player->upkeep->energy_use, z_info->move_energy);
	eq(vocation_rank(&player->vocation, warrior), 1);
	require(!vocation_can_change(player));
	square_set_feat(cave, player->grid, FEAT_LESS);
	require(vocation_can_change(player));
	player->upkeep->energy_use = 0;
	eq(cmdq_push(CMD_CHOOSE_VOCATION), 0);
	cmd_set_arg_string(cmdq_peek(), "vocation", warrior->id);
	cmdq_execute(CTX_GAME);
	eq(player->upkeep->energy_use, 0);

	mon = t_add_monster(cave, grid, "Wolf");
	mflag_off(mon->mflag, MFLAG_VISIBLE);
	require(vocation_can_change(player));
	mflag_on(mon->mflag, MFLAG_VISIBLE);
	require(!vocation_can_change(player));
	eq(cmdq_push(CMD_CHOOSE_VOCATION), 0);
	cmd_set_arg_string(cmdq_peek(), "vocation", fighter->id);
	cmdq_execute(CTX_GAME);
	ptreq(player->vocation.current, warrior);
	eq(player->upkeep->energy_use, 0);
	require(mon_take_hit(mon, player, mon->hp + 1, NULL));
	eq(vocation_victories(&player->vocation, warrior), 1);
	require(vocation_can_change(player));
	eq(cmdq_push(CMD_CHOOSE_VOCATION), 0);
	cmd_set_arg_string(cmdq_peek(), "vocation", fighter->id);
	cmdq_execute(CTX_GAME);
	ptreq(player->vocation.current, fighter);
	eq(vocation_victories(&player->vocation, warrior), 1);
	eq(vocation_victories(&player->vocation, fighter), 0);
	for (i = 0; i < 16; i++)
		eq(vocation_victory(&player->vocation), VOCATION_OK);
	eq(vocation_rank(&player->vocation, fighter), 2);
	require(savefile_save("TestVocation"));
	reset_before_load();
	require(savefile_load("TestVocation", false));
	warrior = vocation_lookup("dq7-warrior");
	fighter = vocation_lookup("dq7-fighter");
	ptreq(player->vocation.current, fighter);
	eq(vocation_victories(&player->vocation, warrior), 1);
	eq(vocation_victories(&player->vocation, fighter), 16);
	eq(vocation_rank(&player->vocation, fighter), 2);
	player->game_type = -1;
	require(!vocation_can_change(player));
	ok;
}

static int test_psx_rank_thresholds(void *state) {
	static const struct {
		const char *id;
		uint32_t thresholds[8];
	} cases[] = {
		{ "dq7-warrior", { 0, 10, 20, 35, 55, 75, 105, 130 } },
		{ "dq7-fighter", { 0, 16, 32, 50, 70, 105, 130, 160 } }
	};
	size_t i, rank;
	struct vocation_state vstate = { 0 };
	reset_before_load();
	for (i = 0; i < N_ELEMENTS(cases); i++) {
		const struct vocation *v = vocation_lookup(cases[i].id);
		notnull(v);
		for (rank = 0; rank < N_ELEMENTS(cases[i].thresholds); rank++) {
			eq(vocation_restore_progress(&vstate, v->id,
				cases[i].thresholds[rank]), VOCATION_OK);
			eq(vocation_rank(&vstate, v), rank + 1);
			vocation_state_clear(&vstate);
			if (rank > 0) {
				eq(vocation_restore_progress(&vstate, v->id,
					cases[i].thresholds[rank] - 1), VOCATION_OK);
				eq(vocation_rank(&vstate, v), rank);
				vocation_state_clear(&vstate);
			}
		}
	}
	ok;
}

static int test_loadgame(void *state) {
	reset_before_load();

	/* Try loading the just-saved game */
	eq(savefile_load("Test1", false), true);

	eq(player->is_dead, false);
	notnull(cave);
	eq(player->chp, player->mhp);
	eq(player->timed[TMD_FOOD], PY_FOOD_FULL - 1);

	ok;
}

static int test_step(void *state) {
	int dir;

	reset_before_load();

	/* Load the saved game */
	eq(savefile_load("Test1", false), true);

	dir = choose_direction(cave, player);
	if (dir >= 0) {
		cmdq_push(CMD_WALK);
		cmd_set_arg_direction(cmdq_peek(), "direction", dir);
		run_game_loop();
		cmdq_push(CMD_WALK);
		cmd_set_arg_direction(cmdq_peek(), "direction",
			reverse_direction(dir));
		run_game_loop();
	}
	eq(player->depth, 1);

	ok;
}

static int test_drop_pickup(void *state) {
	int dir;

	reset_before_load();

	/* Load the saved game */
	eq(savefile_load("Test1", false), true);

	dir = choose_direction(cave, player);
	player->opts.opt[OPT_pickup_inven] = true;
	if (dir >= 0) {
		cmdq_push(CMD_WALK);
		cmd_set_arg_direction(cmdq_peek(), "direction", dir);
		run_game_loop();
		if (player->upkeep->inven[0]->number > 1) {
			cmdq_push(CMD_DROP);
			cmd_set_arg_item(cmdq_peek(), "item",
				player->upkeep->inven[0]);
			cmd_set_arg_number(cmdq_peek(), "quantity", 1);
			run_game_loop();
			eq(square_object(cave, player->grid)->number, 1);
			cmdq_push(CMD_AUTOPICKUP);
			run_game_loop();
		}
		null(square_object(cave, player->grid));
	}

	ok;
}

static int test_drop_eat(void *state) {
	int num = 0;
	int dir;

	reset_before_load();

	/* Load the saved game */
	eq(savefile_load("Test1", false), true);
	num = player->upkeep->inven[0]->number;

	dir = choose_direction(cave, player);
	if (dir >= 0) {
		cmdq_push(CMD_WALK);
		cmd_set_arg_direction(cmdq_peek(), "direction", dir);
		run_game_loop();
		cmdq_push(CMD_DROP);
		cmd_set_arg_item(cmdq_peek(), "item", player->upkeep->inven[0]);
		cmd_set_arg_number(cmdq_peek(), "quantity",
					   player->upkeep->inven[0]->number);
		run_game_loop();
		eq(square_object(cave, player->grid)->number, num);
		cmdq_push(CMD_EAT);
		cmd_set_arg_item(cmdq_peek(), "item",
					 square_object(cave, player->grid));
		run_game_loop();
		if (num > 1) {
			eq(square_object(cave, player->grid)->number, num - 1);
		} else {
			null(square_object(cave, player->grid));
		}
	}

	ok;
}

const char *suite_name = "game/basic";
struct test tests[] = {
	{ "newgame", test_newgame },
	{ "loadgame", test_loadgame },
	{ "step", test_step },
	{ "droppickup", test_drop_pickup },
	{ "dropeat", test_drop_eat },
	{ "legacy-vocation", test_legacy_vocation },
	{ "vocation-roundtrip", test_vocation_roundtrip },
	{ "bad-vocation-saves", test_bad_vocation_saves },
	{ "vocation-in-game", test_vocation_in_game },
	{ "psx-rank-thresholds", test_psx_rank_thresholds },
	{ NULL, NULL }
};
