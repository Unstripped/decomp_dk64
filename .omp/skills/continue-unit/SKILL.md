---
name: continue-unit
description: Run the next DK64 "continue unit": one session that retires whatever decompilation or cleanup debt is cheapest next (unmatched functions, asm data, FAKE/goto/LAYOUT hacks, reviews, warnings, prototypes, func_/D_/unkXX names, magic case values), scored by the weighted debt of autoresearch.sh. Use when asked to continue, run the next unit, or drive the remaining work down.
---

# DK64 continue unit

One unit = measure the debt, apply the names queued by the last unit, keep up to 6 subagent slots
busy on the streams with the most debt, merge each report the moment it lands, close. AGENTS.md rules
always apply (matching build, no game data, build tools only via `tools/dk`). This skill only
allocates work; each stream's procedure lives in its own skill and is followed unchanged:

|Stream|Debt (`tools/debt.py`)|Procedure|Worker|
|---|---|---|---|
|decomp|unmatched functions ×100, asm data bytes ×0.25|`skill://decomp-unit` §1–3 (`data.md` for data)|matching agents, `brief.md`|
|hack|FAKE ×20, goto ×20, LAYOUT ×10, proto-type ×10, open sites ×5|`skill://cleanup-unit` §2–5|`brief-hack.md`|
|polish|unreviewed ×5, cfe warnings ×5, protos mismatch ×5, uninit ×2|`skill://cleanup-unit` §2–5|`brief-polish.md`|
|types|blocked header items in `drafts/cleanup/pending.md`|`cleanup-unit/types-stream.md`|`TypesOwner`|
|names|func_ ×2, m2c names ×2, unkXX field refs ×1, D_ refs ×1, magic cases ×1|[names.md](names.md)|[names-brief.md](names-brief.md)|

Weights are the benchmark's (`autoresearch.sh`); `tools/debt.py` mirrors them. Read each referenced
file when its stream first gets a slot, and again after a context compaction.

## 0. Model

Use the model the user named for every worker spawn (none named: ask once, with the stream mix).
Fallback checks and `--model` selectors: `skill://cleanup-unit` §0.

## 1. Measure

1. `git status` + `git log -3` (unexpected changes are the user's: never stage them). ok-fine:
   `list_projects` (repository = `git remote get-url origin`), `search_concepts` for the files the
   ranking below names. No git identity in the session (`git var GIT_COMMITTER_IDENT` fails): process env only in every
   committing shell (`GIT_AUTHOR_*`/`GIT_COMMITTER_*` + `GIT_CONFIG_*` commit.gpgsign=false), never `.git/config`; the eval
   `commit` bridge cannot see it, so lead commits are `git commit -m ... -- <paths>` (2026-11-26).
2. `bash autoresearch.sh` (full rebuild gate + both reports, ~5 min). It must exit 0: a non-matching
   tree is fixed first, nothing else runs. Note `METRIC debt=` as the unit's start.
3. `tools/dk make expected`; `uv run tools/clint.py compdb`; `uv run tools/protos.py gen --check`.
4. `uv run tools/debt.py --from .scratch/autoresearch/quality.json --progress .scratch/autoresearch/progress.json`
   prints the stream totals and the files holding the most debt; `--stream <s>` ranks one stream.
   Queues per stream: decomp `python3 tools/ledger.py rank`; hack `uv run tools/quality.py rank
   --limit 40`; polish `rank --polish`; types `drafts/cleanup/pending.md`; names `uv run tools/debt.py
   names` ([names.md](names.md)).

## 2. Names window (start of unit, nothing checked out)

Apply the proposals the last unit queued in `drafts/cleanup/names-queue.md` ([names.md](names.md)
"Apply"), gate, `carry`, commit, before any worker copies a file: renames touch many files, and a
copy taken after them never conflicts with them. An empty queue skips this step.

## 3. Slots (rolling, harness cap 6)

Allocate by debt, re-checked at every refill (a merge changes the numbers; `debt.py` on the stream's
own report is enough between full runs):
- decomp: unmatched functions or asm data > 0 → up to 4 slots, before everything else (decomp-unit
  §3 rounds, stop rule included).
- types: 1 slot while `pending.md` has an unheld item or a names worker wrote a header request
  (mixed-meaning fields: union carve keeping the dominant old name, the dominant rename then goes
  through a names window so the ledger carries; 2026-11-20: Actor.unk155 1485 refs).
- the rest split hack / names / polish in proportion to stream debt, at least 1 slot each for a
  stream with debt > 0 and an unexhausted queue item; a stream whose queue is all EXHAUSTED, held or
  blocked gets none, whatever its debt (2026-11-20: hack and polish were all EXHAUSTED, names took
  every slot: one worker per record or per 3-7 neighbouring files' `D_`, or per file of `func_`).
- one src file in one slot at a time (types batches list theirs in `files.txt`); names workers check
  out nothing and never block another slot.
Refill a slot the moment its worker reports and its merge lands. No rounds: nothing waits for the
slowest worker. Names yield falls once every file has had a reader (leftovers: held items, macro uses, rulings):
stop names slots there; a last round split by `debt.py names` rank took only magic cases 594 → 546 (2026-11-29b).
- hack: first every open `uv run tools/fakehunt.py hits` line (one apply item per function: the worker diffs the hit against
  src, merges through `merge_record`, records `diagnose fixed note="fakehunt <recipe|remove|plain> hit <path>"`; a ZERO-PERMUTE
  dir goes to a worker that rewrites the permuter output into readable C; on a reuse site the zeros are the steer re-spelled
  (2026-11-26: 164 zeros on 7 sites): send the census instead), then `rank` top to bottom (`next=retry` included). Run `uv run
  tools/fakehunt.py run` (`--parallel 3 -j 2`) only while no merge is expected: a `--stages recipes --hours 1.5` pass at unit
  start (8-9 min, 42-100 functions) and `--stages as1,permute` between units; never during merges (its as1probe scans hold shared
  dk locks that stall each merge's `make expected`: lost unit 2026-11-25, 27 min). A pure respelling lever goes into
  `tools/variants.py` as a recipe, not into a dispatch. Check a lever's precondition on the target asm before dispatch (unit 2:
  2 fixes of 10 transfers, Q1594/5/7/8/9, Q1602; 2026-11-30: a held Gfx view no FAKE body reads moved nothing; 2026-11-30b: a
  retype that only drops casts on stored addresses gives identical .text, Q1705: compile it once before dispatch). Since
  2026-11-26 every reuse site is censused or screened and all 25 gotos are verified Q0591 shared tails: hack yield needs new
  knowledge or a new lever, not more `rank` retries (2026-11-30: first as1probe multi-round scans on 4 next=retry functions, 9 sites: 0).
  `// LAYOUT:` lines are not sites, so no rung re-tests them: re-check every tag (plain layout, gbi macro; one fast scout, fdiff
  per line) after windows or batches touch tagged lines (2026-11-30: 9 of 84 dropped, rulings.md "ORIG and LAYOUT", Q1697).
- a lever or ruling found mid-unit goes straight back out over every site of its kind (lever scout with asm
  proof, then one worker per file): 2026-11-25c's frame-word placement and three-part reuse census (rulings.md)
  removed ~20 FAKE across 11 files; each census lives in the function's dossier, and every worker also checks
  its functions for untagged reuses so a ruling never leaves hidden steers beside the sites it untags.
- knowledge filing reopens the named functions' OTHER sites and other units' `review` rungs (`--function` names; 2026-11-30b:
  3 reviews -> next=review). File the queue while the workers that produced it are alive and idle, run `quality.py status |
  grep -E "OPEN|stale"`, and send each reopened item to the worker holding its traces (`write agent://<id>`): ledger-only
  follow-up with `new="re-checked against Q...: ..."` (unit 2: 7 functions, minutes each). Do it mid-unit, not only at the
  close: findings filed at the close stale functions no slot can re-measure any more (2026-11-24b: 4 functions, +45 debt).
- polish: uninit reads are almost all original control flow (36880: 34/34 kept); no slots without a function-specific reason.
  While hack is EXHAUSTED, pending.md's polish follow-ups (cast drops, file-local macros, view/type retypes) are the cheap
  remaining work: one item bundle each, brief re-checked against the tree first (2026-11-27: 2 of 4 items had landed), with a
  measure-first stop rule (simulate reach and staleness, `quality.py` Scope.closure + carry's carve logic; 2026-11-28:
  TexImageCmdSpan held, 4 FAKE rungs + 41 reviews for 0). gbi/abi macro and named-constant respellings move no debt
  metric (2026-11-30b: 8 merges, ~90 function reviews, 5170 -> 5170): a slot only when a LAYOUT or FAKE line is among targets.
  A copy editing a body around a FAKE site re-measures that site's `diagnose` before the merge (else it reopens: A2F10 0c76ca).
- emulator names on the Windows host: drive the game only with in-container scripts (`docker exec` gdb / warp_gdb.py), not the
  host wrappers (skill://emulator gotchas 10-13; 2026-11-28 EmuNames28 confirmed D_807530D0 at runtime).

## 4. Merge and record

Per stream, exactly as its skill says: decomp `skill://decomp-unit/merge.md` + `ledger.py record`;
hack/polish/types `skill://cleanup-unit` §5 (`tools/merge_record.py`, `MERGE_RECORD_OK`); names
proposals are not merged: check each against [names.md](names.md) "Check" and apply them with
`tools/names_window.py` as reports land (one window per 2-4 reports; 2026-11-20 windows of 184-570
renames carried every review). A types batch whose sites move to new members stales those
functions' reviews (carry: `not a pure rename`): one ledger-only re-review worker records them
before the next window. Every commit passes the full ROM gate; a merged file's net hacks and cfe
warnings never rise. One `merge_record` at a time (concurrent runs race on `git add drafts/quality`); push
each gated merge at once. Workers' shared dk locks (variants/permute/as1probe) also stall its `make expected`
(2026-11-25: 27 min): expected, never kill them; one permuter run per worker at a time. A names window needs every file it
renames free of worker copies and open types batches: run it before dispatching a worker onto those files (2026-11-24b: R3
window before the batch_18 H re-measure). `[type]`/`[local]` queue lines have no names_window mode: snapshot, edit,
`protos.py gen`, `merge_gate.sh --commit ... --stage <headers> - - <srcs>`, then `carry` (typedef and
record renames carry since a075dea7). A carry gap is a worker-sized tooling fix (patch handed over,
applied by the lead in a quiet window), not a lead re-review. Since 15f27049 the recipe rung scores every
variant: merge_record's sweep takes 5-30 min per file, so keep merges back to back and briefs saying "sweep once
at the end". After a harness restart: resume from `.scratch/<lead>/dispatch.md`; a replaced lead may still run (history://
shows `running`): message it to stop after its current step and check `ps`/`tools/dk --status` for its gate before gating
(2026-11-30: Lead31 re-ran batch A's gate beside Lead32's: a header-only 49858a2c, the src in 0a7a3e54). A merge_record that
died after `COMMITTED` is finished by hand in its own step order (docstring); dead workers' names stay locked, so respawn
them under new names working in the old `.scratch/<A>/` and recording under their OWN new names from the first
line (`--agent`, unit "cleanup <new name>"). A ledger recorded under a dead agent's name is a provenance error:
re-record it under the real name with the note "provenance correction of <sha>: ..." (2026-11-25c, 76a354c7).
quality.py agent names are `[A-Za-z0-9_]` (no `-`): the lead records under a CamelCase spelling of its id (LeadMeasure).
A names window carries its touched files in one chunked `carry` (each finished chunk is appended, so a killed carry
keeps them; rerun the printed `retry:` command), then `--header-carve` ([names.md](names.md) "Apply" 3: span
consecutive windows with `--no-carry` and one carry from the first gate's parent, no commits while a gate runs). The
window refuses uncommitted src/include, so a comment naming a renamed field goes in a separate comment-only gate.

## 5. Close (user asks to stop, or every stream's queue is empty/exhausted/held)

1. No new dispatches; merge what lands. Once every worker is idle: apply the names queue again
   (step 2: the close is the next quiet window), then cleanup-unit §6 steps 2–5 (carry, knowledge
   queue, ROADMAP `### 11` table via `quality.py report --baseline`, `sessions.md` row).
2. `bash autoresearch.sh` again: record start → end debt and each stream's delta in one row of
   [run-log.md](run-log.md) (keep the last ~10).
3. Fold procedure lessons into the file that owns them (this skill for allocation; the stream skills
   for their own procedure), within the size caps (SKILL.md and references ≤ 150 lines, briefs ≤ 180);
   commit `continue-unit skill: <what changed>`.

## Invariants

- `src/` and `include/` change only through the gates (merge_gate / merge_record, the names window).
- Never trade one stream's debt for another's: a rename that adds a cast, a hack fix that adds a
  warning, a carve that unreviews 100 functions without measuring (types-stream.md) all count.
- Never game the score: names describe confirmed behaviour (no `field_0x10`, `padXX`, `data_XXXX`),
  a `// FAKE` tag goes only with its steer, counters and weights are not edited to move the number.
