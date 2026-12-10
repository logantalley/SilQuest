Vocation foundation
===================

Press Ctrl-V to inspect or choose a vocation.  Selection is optional and is
available in normal games when no visible monster is adjacent.  The first
choice is allowed anywhere; subsequent changes require stairs or shafts.
Changing vocation takes a turn; cancelling or reselecting the current vocation
does not.  Unseen monsters may still attack during that turn.
Warrior and Fighter are experimental: they track ranks but grant no abilities
or stat modifiers yet.  Vocation selection at character creation is not yet
implemented.

A player-caused kill advances the current vocation if the monster gives
positive kill experience and its native depth is at least half the deepest
level reached (rounded up).  Summoned, bred, wizard-created, chasm and
statistics-generated deaths do not count.  This is a NarSil-specific farming
guard, not a PSX rule; each eligible monster counts as one victory.

The eight rank thresholds for these two vocations follow the PlayStation
version of Dragon Warrior VII as listed in `this PSX-era guide
<https://github.com/tybitsfox/www/blob/master/tin16/iii/DQ7en.txt>`_.  PSX
combat counts encounters rather than individual monsters; balance is provisional.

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

The example IDs above are illustrative.  Skill effects, class stat modifiers,
and the rest of the PSX vocation catalog still need implementation.
