---
name: cube-agentic-ai-prg-option-bytes
description: Inspect and modify STM32 option bytes through STM32CubeProgrammer.
license: see LICENSE.md
---
# Skill: cubeprog.option-bytes

## Service
Read, check and write STM32 option bytes.

## Tools
| Tool | Call it to | Parameters |
|------|-----------|------------|
| `read_option_bytes` | display the live option-byte values | `port` (default `SWD`) |
| `list_option_byte_definitions` | check which option bytes the device defines | `port`, `device_id`, `device_name`, `data_base_path` (all optional) |
| `write_option_bytes` | write option bytes | `options` (required, e.g. `["IWDG_SW=1"]`); `port` (same selector as the read) |

## What to do
- **Show the option bytes:** call `read_option_bytes`.
- **Does a field exist on this device?** Call `list_option_byte_definitions`.
- **Write:** call `list_stm32_devices`, apply the *Request check* below, call
  `read_option_bytes` to capture the current state, then:
  - for a high-risk option byte, follow *High-risk option bytes* below first;
  - otherwise call `write_option_bytes` with `KEY=VALUE` entries.
- **Lock / RDP level 1 or 2:** use `lock_chip` (security-lock skill), not
  `write_option_bytes`.
- If you know a debug session owns the probe, stop and tell the user.
- Summarize the operation and relevant option-byte values or write outcome;
  relay errors accurately without pasting the raw CLI command or output. A
  repeated request is a new call.
- For a valid, unambiguous routine option-byte operation, do not ask for
  separate conversational approval; the explicit request authorizes it.
  The *High-risk option bytes* safety workflow above still requires its stated
  context and confirmation before a high-risk write.

## High-risk option bytes
Applies to `BOOT_LOCK`, `RDP` level 2, `TZEN`, `SECWM`/`WRP`, `PRODUCT_STATE`,
OEM keys, and any option byte the knowledge base flags as high-risk.
1. Search the knowledge base for that option byte.
2. Start the reply with a blockquote whose first line begins with the bold text
   `⚠️ WARNING`, stating that the effects may be permanent or irreversible (say
   so if the KB has no entry for it), e.g.:
   ```
   > **⚠️ WARNING — `BOOT_LOCK` is a high-risk Option Byte**
   ```
3. Stop at a question list: device reference, current value (`read_option_bytes`
   may run now), available recovery method, explicit confirmation. Do not show
   any write, apply or verify command in this reply, not even with a placeholder.
4. Write only after the user answers. Keep the warning identical for everyone;
   adapt only the level of detail.

## Request check — before every device call
Judge the meaning of the request (any wording, any language); never match words.
1. Determine what the user expects to happen to the device, which board(s) they
   mean, and the parameters.
2. Compare with the tool facts:
   - **Effect:** a write changes the device configuration immediately (an RDP regression also mass-erases the flash); reads change nothing.
   - **Target:** the board selected by `port`; it must appear in `list_stm32_devices`.
   - If the user describes the intended target as unconnected, disconnected,
     or offline, that is a target constraint: a different connected board is
     not a substitute. Do not read or write option bytes on it; explain that
     the requested target is not listed and ask the user to connect it or
     explicitly choose a listed board.
3. On any mismatch (an effect the tool cannot have, a designated board that is
   not listed, several listed boards and none designated, an impossible or conflicting parameter): run nothing on
   the device, tell the user in their language which fact prevents it, offer
   `read_option_bytes` first, and wait for an explicit answer. Never run a "closest" variant
   (dropped expectation, another board).
   Ask one focused clarification question. Do not call `read_option_bytes` or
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

## Documentation (`search_knowledge_base`)
- `06_security_features.md` › *Option bytes with the MCP tools*,
  *High-Risk / Irreversible Option Bytes*.
- `02_cli_reference.md` › *Option bytes `-ob`*.
