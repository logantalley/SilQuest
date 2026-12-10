Vocation foundation
===================

Vocation state is saved with the player.  The module is not yet connected to
character creation, combat, or the user interface.  No vocation content is
enabled.

``lib/gamedata/vocation.txt`` defines vocations independently of their source
game.  IDs use lowercase letters, digits, underscores, and hyphens; keep them
stable and namespace them by game when appropriate.  Each record has this form::

    vocation:example-basic:Example
    rank:0
    learn:example-skill
    rank:10
    learn:example-other-skill

    vocation:example-advanced:Advanced
    requires:example-basic:2
    rank:0

Ranks are numbered from one; their victory thresholds are cumulative and must
increase, starting at zero.  ``requires`` names an already declared vocation
and minimum rank.  Multiple requirements must all be met.  ``learn`` assigns a
stable skill ID to the preceding rank; the same ID can occur in different
vocations.  Switching retains progress and learned IDs.  The caller determines
which victories qualify.

Player save block version 2 stores the current vocation, each vocation's
victories, and learned skill IDs independently.  Version 1 saves load with an
empty vocation state.  Unknown or duplicate IDs are rejected; do not remove or
rename IDs used in saves without a migration.  Learned skills are not rebuilt
from current rank data when loading.  Older builds cannot load version 2 saves.

These are illustrative IDs, not game content.  Skill effects, eligible-victory
rules, and the PSX vocation catalog still need implementation.
