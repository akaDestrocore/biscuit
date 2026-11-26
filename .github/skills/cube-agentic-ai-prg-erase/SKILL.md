---
name: cube-agentic-ai-prg-erase
description: Erase all or selected sectors of STM32 flash memory through STM32CubeProgrammer.
license: see LICENSE.md
---
# Skill: cubeprog.erase
## Service
Erase STM32 internal flash: the full chip or selected sectors.

## Tools
| Tool | Call it to | Parameters |
|------|-----------|------------|
| `list_stm32_devices` | find the target board | — |
| `erase_stm32` | erase flash | `type` (`all`, default, or `sector`); `sectors` (required for `sector`, e.g. `0 1 2` or `[5 10]`); `port` (default `SWD`) |

## What to do
1. Call `list_stm32_devices` and apply the *Request check* below.
2. If you know a debug session owns the probe, stop and tell the user.
3. Call `erase_stm32` with `type="all"`, or `type="sector"` and `sectors`.
4. Summarize the erase type, target, and outcome; relay errors accurately
   without pasting the raw CLI command or output. After a full erase, tell the
   user not to power-cycle the board before programming it.
5. A new or repeated request is a new call.

A valid, unambiguous request to erase authorizes the requested erase. Do not
ask for a separate conversational confirmation just because erasure is
destructive. If the request conflicts with erasure's effects, explain what
would be erased and ask one focused clarification; after the answer makes the
operation valid, call the tool without asking again.

## Request check — before every device call
Judge the meaning of the request (any wording, any language); never match words.
1. Determine what the user expects to happen to the device, which board(s) they
   mean, and the parameters.
2. Compare with the tool facts:
   - **Effect:** a full-chip erase destroys the whole flash content, a sector erase destroys the erased sectors; neither can be undone.
   - **Target:** the board selected by `port`; it must appear in `list_stm32_devices`.
   - If the user describes the intended target as unconnected, disconnected,
     or offline, that is a target constraint: a different connected board is
     not a substitute. Do not erase it; explain that the requested target is
     not listed and ask the user to connect it or explicitly choose a listed
     board.
3. On any mismatch (an effect the tool cannot have, a designated board that is
   not listed, several listed boards and none designated, an impossible or conflicting parameter): run nothing on
   the device, tell the user in their language which fact prevents it, offer
   `read_stm32_memory` to back up the content (or a plain erase after explicit confirmation) first, and wait for an explicit answer. Never run a "closest" variant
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
- Never run `STM32_Programmer_CLI` or host commands yourself.

## Documentation (`search_knowledge_base`)
- `04_programming_guide.md` › *MCP tools — behaviour reference* › *Erasing*.
- `02_cli_reference.md` › *Erase `-e`*.
- `05_troubleshooting.md` › *Firmware does not start after programming*
  (flash-empty boot state after a full erase).