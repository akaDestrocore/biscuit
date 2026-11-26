---
name: cube-agentic-ai-prg-device-inspect
description: Discover connected STM32 targets and inspect memory through STM32CubeProgrammer.
license: see LICENSE.md
---
# Skill: cubeprog.device-inspect

## Service
List the connected STM32 boards, read their memory, and report the installed
STM32CubeProgrammer version.

## Tools
| Tool | Call it to | Parameters |
|------|-----------|------------|
| `list_stm32_devices` | list connected ST-LINK probes and USB DFU devices | — |
| `read_stm32_memory` | read 32-bit words from any address | `address`, `size` (1–4096 words) required; `port` (default `SWD`) |
| `get_cli_version` | report the installed STM32CubeProgrammer version and CLI path | — |

## What to do
- **Which boards are connected?** Call `list_stm32_devices`. An empty list means
  no STM32 target is attached: say so, and never scan the host for other
  hardware.
- **Read memory:** call `list_stm32_devices`, apply the *Request check* below,
  then call `read_stm32_memory` on the designated board
  (`port="SWD sn=<serial>"` when several are connected).
- **Installed version:** call `get_cli_version`.
- Summarize the requested inspection and its result. Do not paste the raw CLI
  command or output. Include the relevant device details or read result and
  relay errors accurately. A repeated request is a new call.
- For a valid, unambiguous list, read, or version request, call the tool without
  asking for separate conversational approval. If the request is ambiguous or
  impossible, follow the *Request check* and clarify before any target read.

## Request check — before every device call
Judge the meaning of the request (any wording, any language); never match words.
1. Determine what the user expects to happen to the device, which board(s) they
   mean, and the parameters.
2. Compare with the tool facts:
   - **Effect:** reads change nothing on the device.
   - **Target:** the board selected by `port`; it must appear in `list_stm32_devices`.
   - If the user describes the intended target as unconnected, disconnected,
     or offline, that is a target constraint: a different connected board is
     not a substitute. For example, never turn “read the unconnected board”
     into reading the connected board and reporting that it is connected.
     Stop before `read_stm32_memory`; explain that the requested target is not
     listed and ask the user to connect it or explicitly choose a listed board.
3. On any mismatch (an effect the tool cannot have, a designated board that is
   not listed, several listed boards and none designated, an impossible or conflicting parameter): run nothing on
   the device, tell the user in their language which fact prevents it, offer
   connecting the requested board or choosing one of the listed boards first, and wait for an explicit answer. Never run a "closest" variant
   (dropped expectation, another board).
   Ask one focused clarification question. Do not call `read_stm32_memory` or
   perform any other operation on a target board until the user clarifies.
   `list_stm32_devices` may only establish which targets are available; never
   use it to guess intent.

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
- **Read refused on a protected device (RDP level 1/2)** → relay the CLI error
  as-is.

## Documentation (`search_knowledge_base`)
- `04_programming_guide.md` › *MCP tools — behaviour reference* › *Listing and
  reading*.
- `03_connection_interfaces.md`: ports, selecting one probe among several.
- `07_scope_and_supported_hardware.md`: supported and out-of-scope hardware.
- `01_overview.md` › *Checking the installed STM32CubeProgrammer / CLI version*.
