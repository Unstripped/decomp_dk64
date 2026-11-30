---
name: emulator
description: Run Donkey Kong 64 under an instrumented ares-64 container to inspect live execution, trace function calls and arguments, find gameplay triggers via coverage breakpoints, and warp across maps. Use when understanding or naming an unknown function, checking which game situations execute code, warping to scenes, or measuring dynamic coverage.
---

# DK64 Emulator & Dynamic Analysis Skill

Use this skill to execute, inspect, and trace Donkey Kong 64 inside the Docker-based ares-64 emulator.
Driving the emulator provides ground-truth runtime evidence (register arguments, struct layouts, return values, caller sites, and execution triggers) to confirm function names and data structures in the decompilation.

## 0. Session Isolation Rules

Every agent MUST run in its own isolated container session:
- Specify `--name <unique_agent_id>` on every command.
- Specify a unique `--vnc-port <port>` (range 5910–5960; port 5900 is reserved for human play).
- All runtime output MUST stay under `emu/` (gitignored). Temporary probes stay in `.scratch/`.
- Always stop your container session when your task completes.

```sh
# Start isolated agent session
python3 tools/emu/emu.py start --name study-act --vnc-port 5925

# Stop session when finished
python3 tools/emu/emu.py stop --name study-act
```

---

## 1. Session Lifecycle CLI

Manage Docker containers (`dk64-emu-<name>`) running ares-64, Xvfb, x11vnc, and the GDB server:

```sh
# Build emulator Docker image (if not already built)
python3 tools/emu/emu.py build

# Start session
python3 tools/emu/emu.py start [--name NAME] [--vnc-port PORT] [--slot SLOT] [--state STATE]

# Inspect session status (container health, uptime, forwarded ports)
python3 tools/emu/emu.py status [--name NAME]

# List all active and stopped sessions
python3 tools/emu/emu.py list

# Stop session container
python3 tools/emu/emu.py stop [--name NAME]
```

### Direct Input & Memory Commands

```sh
# Send controller inputs
python3 tools/emu/emu.py press [--name NAME] [--ms MS] buttons
python3 tools/emu/emu.py hold [--name NAME] buttons
python3 tools/emu/emu.py release [--name NAME] [buttons]

# Capture virtual screen
python3 tools/emu/emu.py screenshot <output.png> [--name NAME]

# Read/write RDRAM
python3 tools/emu/emu.py read <addr> [len] [--name NAME]
python3 tools/emu/emu.py read32 <addr> [--name NAME]
python3 tools/emu/emu.py write <addr> <hexbytes> [--name NAME]
```

---

## 2. Save-State Library vs. Session Slots

The emulator provides two separate state mechanisms:

### (a) Per-Session Slots (Ephemeral)
Each session container has its own private state directory at `emu/sessions/<name>/states/`. Sessions never share slot files.
```sh
# Save/load slot 1-9 in active session
python3 tools/emu/emu.py savestate --name study-act --slot 1
python3 tools/emu/emu.py loadstate --name study-act --slot 1
```

### (b) Save-State Library (Persistent & Shared)
Stored at `emu/states/library/<label>.{bs,json,png}`. Contains known, labeled gameplay moments with recorded map IDs and active overlays.
```sh
# List all states in the library
python3 tools/emu/states.py list

# Save current session into library
python3 tools/emu/states.py save <label> [--name NAME] [--note NOTE]

# Load library state into running session (or boot a new session into it)
python3 tools/emu/states.py load <label> [--name NAME] [--vnc-port PORT]

# Import an existing slot into library
python3 tools/emu/states.py import <label> --slot SLOT [--name NAME] [--note NOTE]

# Remove state from library
python3 tools/emu/states.py rm <label>
```

**Key Library State**: `training_grounds` (map `0xB0`, playable Donkey Kong on Training Grounds). Use this as the default baseline for global function study.

---

## 3. Dynamic Function Coverage Workflow (`coverage.py`)

Measure which functions execute during specific gameplay sequences using GDB breakpoints.

### Coverage Commands

```sh
# 1. Run coverage collection on a saved state (default 20 seconds)
python3 tools/emu/coverage.py run <label> [--seconds S] [--inputs FILE] [--name NAME] [--batch-size B]

# 2. Re-index coverage runs into emu/coverage/index.json
python3 tools/emu/coverage.py index

# 3. Find which states execute a specific function (overlay functions are indexed as "seg:name";
#    a bare overlay name lists every overlay that has it)
python3 tools/emu/coverage.py where <func_or_addr_or_seg:name>

# 4. Compare coverage between two states (e.g. isolate action triggers)
python3 tools/emu/coverage.py diff <label_a> <label_b>

# 5. Display coverage summary
python3 tools/emu/coverage.py summary [--label LABEL]
```

### Input Script Format
Pass scripted inputs via `--inputs <file>`:
```
# Format: action [param] [buttons]
wait 1.5
press start 100
press a 150
hold stick_up
wait 2.0
release stick_up
```

### Performance & Overlay Mechanics
- **Breakpoint Scaling**: GDB must run with `set breakpoint always-inserted on`. Without this, GDB removes and re-inserts breakpoints on every stop, creating 10–15s pauses per stop. With `always-inserted on`, stop latency drops to 15–40 ms.
- **Insertion Rate**: Inserting all ~3,850 functions takes 15–26 s depending on host load.
- **Monotonic Cost Drop**: Breakpoints are removed upon first hit; stop overhead decreases as functions execute. The first-hit storm slows the game a lot: an idle title state needed ~185 s wall to reach the attract transition that takes ~60 s without breakpoints. Give runs that must reach a transition several minutes.
- **Deadline**: `--seconds` is enforced by interrupting the target; without that, `continue` blocks once no unseen function runs.
- **Overlays**: All 9 overlays share VRAM `0x80024000`. The coverage script drops the old overlay's breakpoints at `loadOverlay` (`0x80610350`) entry, and at its return detects the new overlay and arms its functions (recorded in `overlay_transitions` as `new_overlay`/`armed_breakpoints`). Batched runs (`--batch-size`) don't re-arm. Hits are keyed by segment and address.
- **Fall-through splits**: `symbols.fallthrough_entries(seg)` lists "functions" the previous function runs straight into (10 in global, e.g. `func_806138B0` = tail of `func_80613794`; none in overlays). A breakpoint on one wedges ares's GDB stub under the recompiler: `continue` never reports another stop, even for other breakpoints. Coverage skips them (`skipped_fallthrough` in the JSON) and `study.py` refuses them. Never `break *` on one by hand.

---

## 4. Function Study Workflow (`study.py`)

Trace function execution, inspect arguments, dereference pointers, and verify return values.

### Command
```sh
python3 tools/emu/study.py <FUNC_OR_ADDR> [--state STATE] [--hits HITS] [--segment SEG] [--watch ADDR[:LEN]] [--name NAME]
```

### Options
- `FUNC_OR_ADDR`: Function symbol name (e.g. `controllerUpdate`) or hex address (`0x8060AC7C`).
- `--state STATE`: Library state label to load. If omitted, `study.py` automatically selects a state from `emu/coverage/index.json` where the function was hit.
- `--hits HITS`: Maximum invocation stops to trace (default: 3).
- `--segment SEG`: Explicit segment (`boot`, `global`, or overlay name) when an address is ambiguous.
- `--watch ADDR[:LEN]`: Memory read at entry and again at return, reported as changed or not. Not a watchpoint: it cannot find which function writes an address, only whether this call (with its callees) changed it.
- `--name NAME`: Session name (default: `main`).

### Output Dossier (`emu/study/<FUNC>/`)
- `report.md`: Markdown report with:
  - Invocation count and CPU cycles.
  - Return address `$ra` and resolved caller symbol.
  - Input registers: `$a0`–`$a3` and floating-point `$f12`–`$f14`.
  - Stack pointer `$sp` and frame memory.
  - Automatic pointer dereferencing: 0x80-byte memory dumps for any register containing an RDRAM address (`0x80XXXXXX`).
  - Return values `$v0`, `$v1`, and `$f0` captured upon function exit.
  - Memory watch diffs (before vs after execution).
- `screenshot.png`: Screen state at the instant of invocation.
- `data.json`: Machine-readable dump of all captured register and memory states.

---

## 5. Function Probe Workflow (`probe.py`)

Find out what a function does to the game without playing: stop at a natural call, checkpoint it, replay experiments from that exact instant and diff RAM and screen.

```sh
python3 tools/emu/probe.py FUNC... [--list FILE] [--state LABEL] [--segment SEG] [--hit K] [--wait S] [--return-timeout S] \
    [--frames N] [--ret V] [--arg aN=VAL ...] [--no-skip] [--callees] [--summary PATH] [--name NAME]
```

- **Checkpoint**: GDB stops at the K-th entry of FUNC after the state loads (real caller, arguments, frame, every register); `probe.py` presses the ares save hotkey into session slot 9 while GDB holds the CPU. Every experiment loads slot 9 while halted and verifies `$pc`/`$sp`/`$ra` before running.
- **Experiments**: `baseline` (unchanged), `control` (baseline again: run-to-run noise), `skip` (return at entry with `$v0 = --ret`), `args` (overwrite `$a0`–`$a3`). Each runs to FUNC's return (matched by `$sp`, so recursion is safe) and then `--frames` frames (`controllerUpdate` entries).
- **Report** (`emu/probe/<seg>_<FUNC>/report.md`, `data.json`): the call's own RAM writes (entry → return, data symbols resolved, dead stack frames below the caller's `$sp` counted but not listed), return values, `--callees` (functions first entered during the call), and for `skip`/`args` the RAM and pixel differences against baseline minus control noise, plus fault (`__osFaultedThread`) or stall status. Two or more functions also write `emu/probe/summary.{md,json}`.
- **Only ABI-valid interventions**: nothing builds a synthetic call frame. `skip` is valid because no prologue has run yet; `--arg` is for scalars (pointers in the checkpoint are the live ones).
- Cost: ~60 s per function (checkpoint + 3 experiments, 30 frames); `--callees` adds ~20 s of breakpoint arming to the baseline. Event-driven functions may not be called soon after a state loads: raise `--wait` (default 60 s) or use a state taken just before the event.
- A call that does not return within `--return-timeout` (default 30 s wall) is reported as that function's error row, with whatever `--callees` saw in `data.json`; the batch continues. `--segment` applies to every function of a batch.
- **Reading a skip/args effect**: `skip` with `$v0 = 0` faults callers that dereference the result (`__osFaultedThread` set, 0 frames run): that says the caller needs the return value, not what the function does. Changed pixels can be random-number divergence (e.g. the bonus timer's sparkle trail after skipping one `func_806AD260` call): look where `<experiment>/diff.png` is red before crediting the function with them.

---

## 6. Map Warping & Sweeps (`warp.py`)

Warp the running game to any map ID by calling `func_805FF378(map, exit)` at the main loop safe point (`controllerUpdate`).

### Warping to a Map
```sh
python3 tools/emu/warp.py --name NAME 0x22 [EXIT] [--timeout S] [--settle S]
python3 tools/emu/warp.py --name NAME "Cranky's Lab"   # name/substring from tools/emu/maps.tsv
```
- Waits up to `--timeout` (20 s) for `D_8076A0A8` to change; a `hang` needs the map register AND the frame/VI counters to stall. Then waits `--settle` (4.5 s) for the iris wipe before re-reading the map, overlay and taking the screenshot.
- Run at most 2 warp/sweep sessions at once: under 4 concurrent sessions, transitions took 6.5–8.5 s wall and the old 6 s timeout produced false hangs.
- `tools/emu/maps.tsv`: all 224 ids `0x00`–`0xDF` (the per-map byte table `D_807445E0` is 0xE0 long), measured from `training_grounds`: 215 load as requested, `0xB3` is rewritten to `0x1E`, `0xD8`–`0xDF` change the map register and then fault the game thread (`__osFaultedThread`). Names are visual descriptions from one settled frame, not verified titles; fix one when you can tell better.
- `warp.py` checks `__osFaultedThread` and the frame counter after settling too: the map register changes before a map finishes loading, so a register change alone is not success.
- Warping from `training_grounds` works for ids `0x00`–`0xD7`; story flags still come from that save, so late-game maps can look empty.

### Automated Map Sweeps
```sh
python3 tools/emu/warp.py sweep --name NAME --state LABEL --from A --to B --out FILE.tsv [--vnc-port P] [--timeout S] [--settle S]
```
- Restores library state `--state` before every warp, writes ONLY to `--out` (columns `id	name	loaded	overlay	status	notes`, `name` left empty for a human or agent to fill from the screenshot), screenshots to `emu/maps/map_0xNN.png`.
- Restarts the session on `--vnc-port` only after a real crash or hang.

---

## 7. Symbolizer CLI (`symbols.py`)

Resolve addresses to function names and query overlay boundaries from symbol files:

```sh
# Resolve address to symbol
python3 tools/emu/symbols.py addr 0x805FF378
python3 tools/emu/symbols.py addr 0x80024000 --segment menu

# Look up address by function name
python3 tools/emu/symbols.py name controllerUpdate

# List all functions in a segment
python3 tools/emu/symbols.py list global

# Report function counts per segment
python3 tools/emu/symbols.py stats
```

---

## 8. Raw GDB & Low-Level Debugging

For manual inspection or custom scripting:

```sh
# Run GDB command batch against session
python3 tools/emu/emu.py gdb --name <name> "x/8x 0x8076A0A8"

# Load overlay symbols and inspect
python3 tools/emu/emu.py gdb --name <name> --overlay boss "info symbol 0x80024000"

# Interactive GDB shell
python3 tools/emu/emu.py gdb --name <name>
```

---

## 9. Critical Gotchas

1. **Always `break *0xADDR`**: Setting a breakpoint by function name (`break funcname`) causes GDB to inspect MIPS instructions and skip the prologue. This corrupts argument inspection because `$a0`–`$a3` may already be overwritten. Always break on the exact entry address using `break *0x<hex>`.
2. **Never warp by writing globals directly**: `func_805FF378` (`src/global/3C10_map_transition.c`) gates the transition (`D_807444EC == 6 || func_80712798() == 0`), lets `func_80712F10` rewrite or cancel the target, records the old map and runs the transition setup calls. Writing `D_807444E4`/`D_807444E8`/`D_8076A0B2` skips all of that. Always warp through `warp.py`, which calls the function at the `controllerUpdate` safe point.
3. **Overlays share VRAM `0x80024000`**: All 9 overlays load at the same address, so any address from `0x80024000` up to the global segment (`0x805FB300`) is ambiguous. Resolve it with `symbols.py addr ADDR --segment S` only after `symbols.detect_overlay` confirms which overlay is loaded.
4. **ELF load order in GDB**: Always load `file build/dk64.us.elf` *before* `target remote 127.0.0.1:9123`. If GDB connects before loading a 32-bit ELF, it defaults to 64-bit MIPS registers, sign-extending addresses to `0xffffffff80xxxxxx` and failing breakpoint insertions.
5. **Clean up containers**: Always run `python3 tools/emu/emu.py stop --name <name>` when finished. Unstopped containers hold network ports and system RAM.
6. **Naming evidence**: Names follow the AGENTS.md conventions: behaviour confirmed from the matched C. A `study.py` report (caller, arguments, return value, screenshot) is supporting evidence that makes a name stronger; record what it showed in the commit message. Never name a function from a screenshot or a guess alone.
7. **Determinism needs a halted checkpoint**: loading a state and *then* attaching GDB is not reproducible: the game runs on between the F7 load and the attach, so "the K-th call" lands on a different frame (two reloads at the same hit differed in ~220–380 KB of RAM). ares does honour the save (F5) and load (F7) hotkeys while GDB holds the CPU; a state saved halted at an entry and reloaded halted gives a byte-identical 8 MB RDRAM and the same `$pc`/`$sp`/`$ra`, and replays from it differ by 0 bytes after 30 frames. `probe.py` relies on this.
8. **Reading all of RDRAM** (`read_memory(0x80000000, 0x800000)`) takes ~2 s over the GDB stub.
9. **Memory watchpoints** (`awatch`/`watch *(char*)0xADDR` through `emu.py gdb --script`): a plain `continue` keeps stopping at the same pc; each hit must `disable` the watchpoint, `stepi`, then `enable` it again. End a timed run from a `threading.Timer` that posts `interrupt` (`gdb.post_event`). ares reports the stop at the end of the recompiled block, so after an indirect call the pc can already be in the caller: name the accessor from the block, not the exact pc. Working example: `tools/emu/examples/watch_bytes.gdb` (two byte watches, 50 s, per-hit counts and values; edit the `awatch` lines, `labels` and `meta`). Warp before arming watches: under a watch session `call (void)func_805FF378(...)` fails with "No symbol table", so use `warp_gdb.py`'s manual `$a0/$a1/$ra/$pc` fallback first. A write watch on a field written every frame drops the game to ~1/25 speed: break on the store instead (EmuNames30, 2026-11-29).
10. **`__osFaultedThread` is the pointer at `0x800100F4`** (`read32` it; non-zero = the game thread faulted). `0x80761430` is a thread, the value it holds when faulted. An arena death in a fresh-boot warp ends in `playerWarpToSpawnPoint` with map `5` and that fault.
11. **Slow Docker Desktop hosts (Windows)**: one `docker exec gdb-multiarch` call takes 6-25 s (`warp.py`/`states.py` 5 s gdb timeouts then read None), the warp gate refuses for ~40 s after boot, and the game runs at ~1/10 speed with breakpoints armed. Prefer one in-container script per scenario (`docker exec -d C bash /dk64/.scratch/<name>/x.sh`: warp, `xdotool` inputs, gdb, screenshots with `DISPLAY=:99 import -window root`) over many host calls. Warp in-container: `docker exec -e WARP_ACTION=warp -e WARP_TARGET_MAP=<dec> -e WARP_TARGET_EXIT=0 dk64-emu-<name> gdb-multiarch -batch -x /dk64/tools/emu/container/warp_gdb.py` (prints `WARP_RESULT:{...}`, ~14 s). Host `emu.py read32` right after a state load can fail with a `vMustReplyEmpty` handshake error: retry, or read from an in-container gdb call.
12. **Windows scripting and input**: container scripts must be LF (CRLF, e.g. from Python text-mode writes, makes `docker exec -d bash` silently do nothing; `sed -i 's/\r$//'`). The ares save hotkey needs `xdotool keydown F5; sleep 0.1; xdotool keyup F5` (a bare `xdotool key F5` saves nothing); the file lands in `emu/sessions/<name>/states/baserom.us.bs<slot>`. A killed `docker exec` that was driving keys leaves them held (the pad reads a stuck stick, menus ignore input): release every key before each scenario (`export DISPLAY=:99; for k in w a s d j k space Return q e x z; do xdotool keyup $k; done`), then check input reaches the game in the pad words at `0x807ECD10` (third byte = stick X; `d` reads `0x55`).
13. **The state library is per checkout (gitignored) and may be empty.** `arena_ambush` (map `0x9B`, DK controllable, countdown 45) exists on the EmuNames28 checkout; it opens on an intro cinematic (DK not controllable for several seconds) and, at ~1/10 speed under gdb, the arena kills DK about 57 s after load. Contact scenarios therefore need a state taken right before the contact: with breakpoints armed the game is too slow to reach one by playing.
14. **Verify a watched store by disassembly first.** A breakpoint address copied from an earlier report can be the neighbouring field's store: `ActorGlobalState.unk18` is `sb s4,24(s1)` at `0x80679774`, while `0x80679798` (`sb s4,25(s1)`) is `chargeHitReceived`, so two units' runs (EmuFieldsU5, EmuNames28) never watched unk18 (EmuNames31, 2026-11-30). Before arming, disassemble in the container (`gdb-multiarch -batch -ex "file /dk64/build/global.elf" -ex "x/14i 0x80679770"`) and match the store's base register and offset to the struct field. Then check the scenario can reach the store at all: the map `0x9B` arena enemies have no event-8 rows in `gActorTypeCollisionTables`, so no attack there sets unk18.

---

## 10. Feeding Study Results into Decompilation

When a function is studied via `study.py <FUNC>`:
1. Review `emu/study/<FUNC>/report.md` for argument structures, pointer dereferences, and caller return addresses.
2. Confirm the behavioral purpose of the function against the decompiled C in `src/`.
3. Rename the symbol in `symbol_addrs.us.txt` (or `symbol_addrs.<overlay>.us.txt`):
   ```
   controllerUpdate = 0x8060AC7C; // type:func
   ```
4. Update header prototypes (e.g. `include/actor.h` or `include/common.h`).
5. Re-run `tools/dk make split` to regenerate asm references with the new name.
6. Check matching build with `tools/dk make`.

---

## 11. Improve This Skill

Update this skill file (`.omp/skills/emulator/SKILL.md`) whenever an emulator workflow or GDB procedure is improved, or when new breakpoint or overlay gotchas are discovered.
