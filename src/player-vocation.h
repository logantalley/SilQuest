#ifndef PLAYER_VOCATION_H
#define PLAYER_VOCATION_H

#include "h-basic.h"

struct file_parser;
struct command;
struct monster;
struct player;

struct vocation_skill {
	struct vocation_skill *next;
	char *id;
};

struct vocation_rank {
	struct vocation_rank *next;
	uint32_t victories;
	struct vocation_skill *skills;
};

struct vocation_requirement {
	struct vocation_requirement *next;
	const struct vocation *vocation;
	unsigned int rank;
};

struct vocation {
	struct vocation *next;
	char *id;
	char *name;
	struct vocation_rank *ranks;
	struct vocation_requirement *requirements;
};

struct vocation_progress {
	struct vocation_progress *next;
	const struct vocation *vocation;
	uint32_t victories;
};

struct vocation_state {
	const struct vocation *current;
	struct vocation_progress *progress;
	struct vocation_skill *learned;
};

enum vocation_result {
	VOCATION_OK,
	VOCATION_UNKNOWN,
	VOCATION_LOCKED,
	VOCATION_INACTIVE,
	VOCATION_MASTERED,
	VOCATION_DUPLICATE
};

extern struct vocation *vocations;
extern struct file_parser vocation_parser;

const struct vocation *vocation_lookup(const char *id);
unsigned int vocation_rank(const struct vocation_state *state,
	const struct vocation *vocation);
uint32_t vocation_victories(const struct vocation_state *state,
	const struct vocation *vocation);
bool vocation_has_skill(const struct vocation_state *state, const char *id);
enum vocation_result vocation_choose(struct vocation_state *state, const char *id);
enum vocation_result vocation_victory(struct vocation_state *state);
enum vocation_result vocation_restore_progress(struct vocation_state *state,
	const char *id, uint32_t victories);
enum vocation_result vocation_restore_skill(struct vocation_state *state,
	const char *id);
enum vocation_result vocation_restore_current(struct vocation_state *state,
	const char *id);
size_t vocation_count(void);
size_t vocation_skill_count(void);
void vocation_state_clear(struct vocation_state *state);
void vocation_record_kill(struct player *p, const struct monster *mon,
	bool by_player, bool stats, bool chasm, int32_t experience);
bool vocation_can_change(const struct player *p);
void do_cmd_choose_vocation(struct command *cmd);

#endif
