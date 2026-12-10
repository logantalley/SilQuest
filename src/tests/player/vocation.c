#include "unit-test.h"
#include "datafile.h"
#include "monster.h"
#include "player.h"
#include "player-vocation.h"

NOSETUP
NOTEARDOWN

static int test_parser(void *state)
{
	struct parser *p = vocation_parser.init();

	eq(parser_parse(p, "rank:0"), PARSE_ERROR_MISSING_RECORD_HEADER);
	eq(parser_parse(p, "learn:skill"), PARSE_ERROR_MISSING_RECORD_HEADER);
	eq(parser_parse(p, "requires:first:1"), PARSE_ERROR_MISSING_RECORD_HEADER);
	eq(parser_parse(p, "vocation:Bad.id:Bad"), PARSE_ERROR_INVALID_VALUE);
	eq(parser_parse(p, "vocation:first:First"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "vocation:first:Duplicate"), PARSE_ERROR_DUPLICATED_SYMBOL);
	eq(parser_parse(p, "rank:1"), PARSE_ERROR_INVALID_VALUE);
	eq(parser_parse(p, "rank:0"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "learn:shared"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "rank:2"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "rank:2"), PARSE_ERROR_INVALID_VALUE);
	eq(parser_parse(p, "learn:shared"), PARSE_ERROR_DUPLICATED_SYMBOL);
	eq(parser_parse(p, "vocation:second:Second"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "requires:missing:1"), PARSE_ERROR_INVALID_VALUE);
	eq(parser_parse(p, "requires:second:1"), PARSE_ERROR_INVALID_VALUE);
	eq(parser_parse(p, "requires:first:3"), PARSE_ERROR_INVALID_VALUE);
	eq(parser_parse(p, "requires:first:2"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "requires:first:1"), PARSE_ERROR_DUPLICATED_SYMBOL);
	eq(vocation_parser.finish(p), PARSE_ERROR_MISSING_FIELD);
	eq(parser_parse(p, "rank:0"), PARSE_ERROR_NONE);
	eq(vocation_parser.finish(p), PARSE_ERROR_NONE);
	vocation_parser.cleanup();
	ok;
}

static int test_progression(void *state)
{
	struct parser *p = vocation_parser.init();
	struct vocation_state character = { 0 };
	struct vocation_state other = { 0 };
	const struct vocation *first, *second;
	struct vocation_skill *skill;
	int shared = 0;

	eq(parser_parse(p, "vocation:first:First"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "rank:0"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "learn:shared"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "rank:2"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "learn:first_skill"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "vocation:alternate:Alternate"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "rank:0"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "learn:alternate_skill"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "vocation:second:Second"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "requires:first:2"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "rank:0"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "learn:shared"), PARSE_ERROR_NONE);
	eq(parser_parse(p, "learn:second_skill"), PARSE_ERROR_NONE);
	eq(vocation_parser.finish(p), PARSE_ERROR_NONE);
	first = vocation_lookup("first");
	second = vocation_lookup("second");
	notnull(first);
	notnull(second);

	eq(vocation_victory(&character), VOCATION_INACTIVE);
	eq(vocation_choose(&character, "missing"), VOCATION_UNKNOWN);
	eq(vocation_choose(&character, NULL), VOCATION_UNKNOWN);
	eq(vocation_choose(&character, "second"), VOCATION_LOCKED);
	null(character.current);
	eq(vocation_choose(&character, "first"), VOCATION_OK);
	eq(vocation_rank(&character, first), 1);
	require(vocation_has_skill(&character, "shared"));
	require(!vocation_has_skill(&character, "first_skill"));
	eq(vocation_victory(&character), VOCATION_OK);
	eq(vocation_rank(&character, first), 1);
	eq(vocation_choose(&character, "alternate"), VOCATION_OK);
	require(vocation_has_skill(&character, "shared"));
	eq(vocation_choose(&character, "first"), VOCATION_OK);
	require(vocation_has_skill(&character, "alternate_skill"));
	eq(vocation_choose(&character, "second"), VOCATION_LOCKED);
	ptreq(character.current, first);
	eq(vocation_victory(&character), VOCATION_OK);
	eq(vocation_rank(&character, first), 2);
	require(vocation_has_skill(&character, "first_skill"));
	eq(vocation_victory(&character), VOCATION_MASTERED);
	eq(vocation_choose(&character, "second"), VOCATION_OK);
	eq(vocation_rank(&character, second), 1);
	require(vocation_has_skill(&character, "first_skill"));
	require(vocation_has_skill(&character, "second_skill"));
	for (skill = character.learned; skill; skill = skill->next)
		if (streq(skill->id, "shared")) shared++;
	eq(shared, 1);
	eq(vocation_choose(&other, "second"), VOCATION_LOCKED);
	require(!vocation_has_skill(&other, "first_skill"));
	eq(vocation_victory(&character), VOCATION_MASTERED);
	eq(vocation_choose(&character, "first"), VOCATION_OK);
	eq(vocation_rank(&character, first), 2);
	require(vocation_has_skill(&character, "second_skill"));
	vocation_state_clear(&character);
	null(character.current);
	null(character.progress);
	null(character.learned);
	vocation_state_clear(&other);
	vocation_parser.cleanup();
	ok;
}

static int test_kill_eligibility(void *state)
{
	struct parser *parser = vocation_parser.init();
	struct player p = { 0 };
	struct monster_race race = { 0 };
	struct monster mon = { 0 };
	const struct vocation *v;

	eq(parser_parse(parser, "vocation:test:Test"), PARSE_ERROR_NONE);
	eq(parser_parse(parser, "rank:0"), PARSE_ERROR_NONE);
	eq(parser_parse(parser, "rank:3"), PARSE_ERROR_NONE);
	eq(vocation_parser.finish(parser), PARSE_ERROR_NONE);
	v = vocation_lookup("test");
	mon.race = &race;
	mon.origin = ORIGIN_DROP;
	race.level = 3;
	p.max_depth = 5;

	vocation_record_kill(&p, &mon, true, false, false, 1);
	eq(vocation_victories(&p.vocation, v), 0);
	eq(vocation_choose(&p.vocation, "test"), VOCATION_OK);
	vocation_record_kill(&p, &mon, false, false, false, 1);
	vocation_record_kill(&p, &mon, true, true, false, 1);
	vocation_record_kill(&p, &mon, true, false, true, 1);
	vocation_record_kill(&p, &mon, true, false, false, 0);
	mon.origin = ORIGIN_DROP_BREED;
	vocation_record_kill(&p, &mon, true, false, false, 1);
	mon.origin = ORIGIN_DROP_SUMMON;
	vocation_record_kill(&p, &mon, true, false, false, 1);
	mon.origin = ORIGIN_DROP_WIZARD;
	vocation_record_kill(&p, &mon, true, false, false, 1);
	mon.origin = ORIGIN_DROP;
	race.level = 2;
	vocation_record_kill(&p, &mon, true, false, false, 1);
	eq(vocation_victories(&p.vocation, v), 0);
	race.level = 3;
	vocation_record_kill(&p, &mon, true, false, false, 1);
	eq(vocation_victories(&p.vocation, v), 1);
	eq(vocation_rank(&p.vocation, v), 1);
	vocation_state_clear(&p.vocation);
	vocation_parser.cleanup();
	ok;
}

const char *suite_name = "player/vocation";
struct test tests[] = {
	{ "parser", test_parser },
	{ "progression", test_progression },
	{ "kill-eligibility", test_kill_eligibility },
	{ NULL, NULL },
};
