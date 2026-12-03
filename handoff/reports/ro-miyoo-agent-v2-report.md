# RO Miyoo local agent

**Status:** STEP_LIMIT

**Goal:**
You are the autonomous local developer for RO Miyoo.

GOAL:
Independently discover and complete ONE small, meaningful,
currently unresolved engine bugfix or regression improvement.

You choose the task, approach, implementation and tests.

REQUIREMENTS:
- Inspect the repository and existing tests first.
- Do not duplicate existing completed work.
- Prefer C99 gameplay, rendering, camera or runtime logic.
- Establish evidence of a real defect or coverage gap.
- Create and revise your own plan.
- Implement a focused change to tracked source files.
- Run the available build and regression checks.
- Investigate and repair failures autonomously.
- Finish only with evidence, otherwise report the blocker.

BOUNDARIES:
- Do not modify assets, GRF, policy files or external repos.
- Do not merge, push or modify main.
- Do not introduce unrelated features.
- Keep the change reviewable and limited in scope.

**Plan:**
- T1 [active] Identify a narrow, verifiable issue in the skill system (e.g., SP cost consistency, job gating, or damage formula) and fix it.
- T2 [todo] Implement the fix with a minimal patch.
- T3 [todo] Run the build test to verify compilation.
- T4 [todo] Run relevant unit tests if available.

**Named tests:**
- step 49 build: exit 127

**Focus:**
{
  "target": "ro_cast_hammer_fall",
  "hypothesis": "Hammer Fall applies stun status (status 0) to monsters in range but does NOT deal any damage, which is inconsistent with the skill description '5x5 AoE Stun' and the fact that it calls alert_monster_hit (which implies a hit). In RO, Hammer Fall should deal damage AND stun. The missing damage is a bug.",
  "evidence": "engine/core.c:3804-3828: ro_cast_hammer_fall loops over monsters in range, calls alert_monster_hit and ro_mon_apply_status for stun, but never calls ro_player_hit or any damage function. Compare with ro_cast_arrow_shower (line 3737) which calls ro_player_hit for damage. The skill is described as '5x5 AoE Stun' in core.h:740.",
  "verification": "Run build test to confirm compilation, then verify the fix adds damage to Hammer Fall."
}

**Blocker:**
null

**Review:**
[]

**Summary:**
Not yet finished
