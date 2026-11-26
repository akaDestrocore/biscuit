---
name: cube-agentic-ai-prg-security-lock
description: Lock STM32 devices at RDP level 1 or 2 using OEM password protection through STM32CubeProgrammer.
license: see LICENSE.md
---
# Skill: cubeprog.security-lock

## Service
Lock STM32 devices with RDP regression with password (OEM1 key → RDP level 1,
OEM2 key → RDP level 2), or report whether a device supports it.

## Tools
| Tool | Call it to | Parameters |
|------|-----------|------------|
| `lock_chip` | lock, or report support when `password` is omitted | `level` (`rdp1` / `rdp2`) and `password` (array of `0x`+8-hex-digit words) to lock; `port` (default `SWD`); `device_id`; `data_base_path` |

## What to do
- **Lock, no board named:** call `lock_chip` **once** with a bare `port="SWD"`,
  `level` and `password`. It locks every connected board and reports each one.
  Do not list the boards first, do not loop over serials, never ask which board.
- **Lock one named board:** call `list_stm32_devices`, apply the *Request
  check* below, then call `lock_chip` with `port="SWD sn=<serial>"`.
- **Password:** pass the words as given; a single word is completed by the
  tool. Never ask how to pad it, and state per-family word counts only when the
  knowledge base gives them.
- **Support question:** call `lock_chip` without `password` and combine the
  answer with `search_knowledge_base`.
- **Unlock request:** the tool does not unlock; give the CLI / GUI procedure
  from the knowledge base.
- If you know a debug session owns the probe, stop and tell the user.
- Summarize the outcome for each board. Relay per-board errors (unsupported
  device, connection error) accurately without retrying; do not paste the raw
  CLI command or output.
- A valid lock request with the required parameters authorizes the lock. Do not
  ask for a separate conversational confirmation; if the target or requested
  effect does not match the tool, apply the *Request check* instead.

## Request check — before every device call
Judge the meaning of the request (any wording, any language); never match words.
1. Determine what the user expects to happen to the device, which board(s) they
   mean, and the parameters.
2. Compare with the tool facts:
   - **Effect:** locking restricts debug and memory access; only the same password regresses it, and the regression erases the flash.
   - **Target:** a bare `port="SWD"` acts on every connected board; a board the user names must appear in `list_stm32_devices`.
   - If the user describes the intended target as unconnected, disconnected,
     or offline, that is a target constraint: do not lock any other connected
     board as a substitute. Explain that the requested target is not listed
     and ask the user to connect it or explicitly choose a listed board.
3. On any mismatch (an effect the tool cannot have, a designated board that is
   not listed, an impossible or conflicting parameter): run nothing on
   the device, tell the user in their language which fact prevents it, offer
   doing nothing, or `lock_chip` without `password` to only report support first, and wait for an explicit answer. Never run a "closest" variant
   (dropped expectation, another board).
   Ask one focused clarification question. Do not perform any operation on a
   target board until the user clarifies. `list_stm32_devices` may only
   establish which targets are available; never use it to guess intent.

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
- `06_security_features.md` › *Locking with the `lock_chip` MCP tool*,
  *Number of password words*, *Password value restrictions*, *Unlocking (RDP
  regression) with the password*, *Removing / disabling the password*,
  *Family-specific RDP level availability — STM32C5*.
