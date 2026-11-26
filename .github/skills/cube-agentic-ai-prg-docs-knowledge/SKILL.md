---
name: cube-agentic-ai-prg-docs-knowledge
description: Search bundled STM32CubeProgrammer documentation for source-grounded usage and troubleshooting guidance.
license: see LICENSE.md
---
# Skill: cubeprog.docs

## Service
Answer STM32CubeProgrammer questions from the bundled knowledge base. This is
the only service that works when STM32CubeProgrammer is not installed (use it
to answer "how do I install the `programmer` bundle?").

## Tools
| Tool | Call it to | Parameters |
|------|-----------|------------|
| `search_knowledge_base` | full-text search over the bundled documentation | `query` |

## What to do
1. Call `search_knowledge_base` **before** answering any factual question about
   STM32CubeProgrammer, and answer only from the results. If nothing is found,
   say that the information was not found in the knowledge base.
2. Summarize the relevant returned information in the reply; do not paste the
   raw tool output. End the reply with the link returned by the tool, as a
   clickable Markdown hyperlink:
   `[STM32CubeProgrammer online documentation](https://dev.st.com/stm32cube-docs/prog)`.
   Show only this link: no knowledge-base resource ids or file names. Keep it
   even when you paraphrase the results.
3. Exception — **version questions** (installed STM32CubeProgrammer/CLI or
   connector version): the result carries no documentation link; do not add
   one. Use `get_cli_version` for the installed CLI version.
4. Out-of-scope requests (non-ST hardware, host tasks): call no tool and reply
   with the out-of-scope sentence of `07_scope_and_supported_hardware.md`.
5. For an in-scope documentation question, the question itself authorizes the
   search; call `search_knowledge_base` without asking for separate approval.

## Coverage
Overview and installation of the STM32CubeProgrammer bundle (how the CLI is
located, how to check the installed version with `STM32_Programmer_CLI
--version`, which version is used when several are installed — see
`01_overview.md`), CLI reference, connection interfaces, programming guide
(starting the application only when explicitly requested with a separate
`--start` command;
requests that cannot be executed as stated — a generic check comparing the
request's expected effect and target board with what each operation actually
does, independent of wording or language, including treating an explicitly
unconnected target as distinct from any other listed board, and asking for
clarification without reading a target board when a request is ambiguous or
impossible. For a valid explicit device request, it says to call the tool
without redundant confirmation, except that flashing a new or changed image
needs one blocking approval naming its path and SHA-256 (*Image approval — when
to ask*); conflicting requests require a focused
clarification first. It also documents concise user-facing summaries of tool
results rather than pasting raw command output. MCP tools behaviour reference:
parameters, defaults and results of every tool), troubleshooting (including
`DEV_CONNECT_ERR` caused by a probe held by a debug session, the connection
guard, firmware that only runs after an unplug/replug because the device
latched the flash-empty boot state, and a start step that fails after a
successful download), security features (option-byte tools, `lock_chip`
multi-board behaviour, RDP/OEM keys, TrustZone, high-risk/irreversible option
bytes such as `BOOT_LOCK`), team contacts, and scope/supported hardware
(in-scope STM32 workflows vs. out-of-scope non-ST devices).
