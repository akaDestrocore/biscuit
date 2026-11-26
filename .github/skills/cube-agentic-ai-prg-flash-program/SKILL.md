---
name: cube-agentic-ai-prg-flash-program
description: Program firmware to STM32 internal or external flash with verification through STM32CubeProgrammer.
license: see LICENSE.md
---
# Skill: cubeprog.flash-program

## Service
Program a firmware image into STM32 internal flash, or into external flash
through a `.stldr` loader, with verification.

## Tools
| Tool | Call it to | Parameters |
|------|-----------|------------|
| `list_stm32_devices` | find the target board | — |
| `program_stm32` | program and verify internal flash | `file` (required); `port` (default `SWD`); `address` (raw `.bin` only, optional); `mode`; `tzen`; `reset` (omit unless a reset or start is requested) |
| `program_stm32_external_flash` | program external flash | `file`, `loader` (required); `port`; `address`; `mode` |

## What to do
1. Use the file path the user gave. If only a folder or a bare name is given,
   find the file with the workspace file search, never with the shell.
2. Call `list_stm32_devices` and apply the *Request check* below.
3. Stop and tell the user instead of programming only if the conversation
   already shows that a debug session owns the probe, or that the build
   producing the file failed. Never ask the user to confirm either point.
4. **Image approval.** On every flash request, recompute the file's SHA-256
   now (never reuse a hash from an earlier request, the file may have been
   rebuilt) with a read-only hash
   command (the only host command allowed here, for example `Get-FileHash` on
   Windows or `sha256sum` elsewhere) or a workspace tool, then compare the
   image (path + SHA-256) with the images already flashed or approved in this
   chat:
   - **Same image** (or a request that already names the matching SHA-256) →
     go to step 5 with no question.
   - **New or changed image** (rebuild, regeneration or change since, or a
     different SHA-256) → end the turn with one blocking ask-questions approval
     naming the image path, its SHA-256 and all target boards in a single
     question (never one question per board), stating that nothing else runs
     until it is answered. Flash only after a yes; after a no, run
     nothing.
   - **Change → regeneration → build, then flash/test** (the request includes
     flashing or testing, or an image of this project was already flashed in
     this chat) → before any change, regeneration or build starts, ask **once**
     (ask-questions tool) whether to flash and test the image this build will
     produce, naming the project and all target boards. A yes covers the image
     that this sequence produces: after the build, compute its SHA-256, flash it
     with no second question and report the new SHA-256 in the result. It
     covers only this sequence; a later rebuild is a new image. On a no, or when
     no up-front answer exists, flash nothing after the build and apply the
     **New or changed image** rule: end the turn with the blocking approval.
     Never finish a build that produced an unflashed image without either
     flashing it or asking this question.
   Never ask about a debug session or the build result. If the SHA-256 cannot
   be computed, still ask the single approval naming the path and boards and
   say the digest is not available; never refuse or stop flashing because of
   the missing digest.
5. Call `program_stm32` (or `program_stm32_external_flash` with the `.stldr`
   loader). Use `port="SWD sn=<serial>"` when several boards are connected, or
   `port="auto"` for a single USB DFU target. Do not add an erase. For
   `program_stm32`, omit `reset`: programming and verification do not reset or
   start the application. Set `reset="run"` or `reset="auto"` only when the user
   explicitly asks, in the current request, to start the application — never on
   your own, never to "check" the firmware, and never because an earlier
   request did.
6. Reply with this summary, each line once, without pasting the raw CLI
   command or output. When an image is waiting for a decision (an approval
   question is pending, or a build produced an image that was not flashed), the
   **first line** is "**Pending decision:** approve flashing `<file>` (SHA-256
   `<hash>`) to `<board>`" and nothing was flashed; this line comes before any
   "not run" list. Otherwise:
   - **Result:** ✅ OK (flash written and verified) or ❌ FAILED (with the CLI
     error and the hint from the tool).
   - **Target:** board name and probe serial.
   - **File / image range:** file name and its address range, if computed.
   - **SHA-256:** if computed; otherwise "not computed".
   - **Application:** "not started" by default. When a start was requested:
     "started and running", or "not running" plus the cause the tool reports.
   Compute the SHA-256 and address range read-only when you can; never ask the
   user for them.
7. A new or repeated request is a new call; never reuse an earlier result.
   Re-running the tool is not a reason to ask again: a repeat of the **same
   image** is flashed immediately.

**Approval only for a new image:** A valid request that names the file and has
an unambiguous target authorizes programming of an image already flashed or
approved in this chat (same path and SHA-256), every time, with no "confirm",
"approve" or "authorize" question just because programming is destructive. A
new or changed image needs the single blocking approval of step 4. Never ask
about a debug session or the build result. If the
request conflicts with programming's effects or the target is ambiguous, state
what would be overwritten and ask one focused clarification. Once the user
clarifies, re-check and call the tool without asking for confirmation again.

KB: `04_programming_guide.md` › *Image approval — when to ask*.

## Request check — before every device call
Judge the meaning of the request (any wording, any language); never match words.
1. Determine what the user expects to happen to the device, which board(s) they
   mean, and the parameters.
2. Compare with the tool facts:
   - **Effect:** programming overwrites every region the image covers; it cannot be undone. Keeping a region the image does not cover (e.g. the bootloader) is allowed: compare the image's address range with that region and ask only if they overlap.
   - **Target:** the board selected by `port`; it must appear in `list_stm32_devices`.
   - If the user describes the intended target as unconnected, disconnected,
     or offline, that is a target constraint: a different connected board is
     not a substitute. Do not program it; explain that the requested target is
     not listed and ask the user to connect it or explicitly choose a listed
     board.
3. On any mismatch (an effect the tool cannot have, a designated board that is
   not listed, several listed boards and none designated, an impossible or conflicting parameter): run nothing on
   the device, tell the user in their language which fact prevents it, offer
   `read_stm32_memory` to back up the region first, and wait for an explicit answer. Never run a "closest" variant
   (dropped expectation, another board).
   Ask one focused clarification question. Do not perform any operation on a
   target board—including a read-only memory or option-byte read—until the user
   clarifies. `list_stm32_devices` may only establish which targets are
   available; never use it to guess intent.

KB: `04_programming_guide.md` › *Requests that cannot be executed as stated*.

## On errors
- **"STM32CubeProgrammer is not installed"** → ask the user to install the
  `programmer` bundle (or set `--cli-path` / `STM32_PROGRAMMER_CLI`) and restart
  the server. Do not retry. KB: `01_overview.md` › *Installing STM32CubeProgrammer
  for this connector*.
- **Connection error** → if a debug session owns the probe (`DEV_CONNECT_ERR`),
  stop: it is "probe busy", not "board disconnected", and `mode=UR` is forbidden.
  Otherwise follow the hint returned by the tool, retry **once**, then stop and
  report. KB: `05_troubleshooting.md` › *ST-LINK error (DEV_CONNECT_ERR)*.
- **Command blocked by the connection guard** → ask the user to fix the
  connection, then call `list_stm32_devices` before trying again. KB:
  `05_troubleshooting.md` › *Connect commands refused after repeated
  failures (connection guard)*.
- Never run `STM32_Programmer_CLI` or other host commands yourself, with one
  exception: the read-only SHA-256 hash of the image file (step 4).
- **Verified download, then a failed start** → do not re-program; report that
  the application did not start and point to the file, address and boot
  configuration.
- **Core "locked up" after the start** → the start ran but the firmware faulted
  at once: report the application as **not running**, even if the CLI also
  printed a start success line. Do not re-program. KB: `05_troubleshooting.md` ›
  *Programming succeeds but the start step reports an error*.
  
## Documentation (`search_knowledge_base`)
- `04_programming_guide.md` › *MCP tools — behaviour reference*: parameters,
  default `.bin` address, `reset` values, external flash.
- `05_troubleshooting.md` › *Firmware does not start after programming*,
  *Programming succeeds but the start step reports an error*.
- `03_connection_interfaces.md`: ports, USB DFU `auto`, several probes.