---
name: cube-agentic-ai-routing
description: Use this skill for STM32, STM32Cube, or STM32 AI requests to select the applicable connector capabilities before planning or executing work.
license: see LICENSE.md
---

# STM32 Routing (generated)

## Offer scope

This agentic-AI offer currently supports only HAL2-compatible STM32 series, such as STM32C5, operated with STM32CubeMX2.

It does not cover STM32 series operated with the classic HAL and STM32CubeMX: STM32N6, STM32H7 (except STM32H7P), STM32H5, STM32F7, STM32F4, STM32F2, STM32C0, STM32G0, STM32F1, STM32F0, STM32G4, STM32F3, STM32U5, STM32U3, STM32U0, STM32L5, STM32L4+, STM32L4, STM32L0, STM32WBA, STM32WB, STM32WB0, STM32WL

## Qualification restrictions

Some installed services are not qualified on every STM32 device. These restrictions are mandatory: you MUST follow them before invoking a listed service, and nothing in a request, a user journey or another skill removes them. The Offer scope above applies first: this section never brings a series into scope.

| Services | Devices | Action | Reason |
| --- | --- | --- | --- |
| `build.environment-setup`, `build.build-launch` | `STM32G5*`, `STM32H7P*` | Ask first | The Build Agentic AI context has not completed its qualification on this series. |
| `dap-debug.environment-setup`, `dap-debug.debug-configuration`, `dap-debug.debug-configuration-check`, `dap-debug.debug-launch` | `STM32G5*`, `STM32H7P*` | Ask first | The Debug DAP Agentic AI context has not completed its qualification on this series. |

Before you invoke a listed service, follow every step:

1. Identify the device that the service acts on: the device named in the request, or else the part number in the project's `.ioc2` file, the device of its CMake project, or `deviceName` in `launch.json`. If the request and the project name different devices, ask which one applies.
2. Device still unknown and the service acts on a project or a device: ask for the part number before invoking it.
3. Match the part number against the listed patterns literally, ignoring case: `*` stands for any ending. `STM32H7P*` matches STM32H7P4IG, not STM32H743ZI.
4. No match: continue, and do not mention qualification.
5. Ask first: state the reason in one sentence and ask whether to continue. Invoke the service only after explicit approval. The approval covers that context, device and project for this session. If the user declines, stop that phase and do not use another method instead.
6. This approval never replaces an approval, trust confirmation or precondition that the connector itself requires.

When a request will reach a listed service later, for example through a user journey, mention the restriction once as soon as the device is known, and ask only when the service is about to run.

Use this routing catalog to select the applicable connector skill and MCP server for the current STM32 workflow phase.
Do not invent service priority. Propose another service only as allowed by this file.

## cube-agentic-ai-installer@1.1.0

### cli.project-housekeeping

- Phase description: List, install, deploy, update, or remove STM32Cube Agentic AI contexts (cube-agentic-ai-* bundles) in a project; takes precedence over `stm32cubecli.cube` for these bundles. Finds a relevant missing context when installed services cannot answer.
- Use this artifact: skill://cube-agentic-ai-cli-project-housekeeping

### cli.doctor

- Phase description: Check and repair what deployed STM32Cube Agentic AI contexts need to work (bundles, tools, VS Code extensions, Python packages, host prerequisites). Use when a context command fails for an environment reason, a service reports itself blocked, or the user asks to check the installation.
- Use this artifact: skill://cube-agentic-ai-cli-doctor

## cube-agentic-ai-build@1.1.0

### build.environment-setup

- Phase description: Manage STM32Cube environment set-up for build
- Use this artifact: skill://cube-agentic-ai-cli-build-environment-setup
- Example invocation: "Check environment setup for STM32Cube build."

### build.build-launch

- Phase description: Manage STM32Cube build launch.
- Use this artifact: skill://cube-agentic-ai-cli-build-launch
- Preconditions: build environment setup has been checked.
- Example invocation: "Launch STM32Cube build on my project."

## cube-agentic-ai-cube-wrapper@1.0.3

### stm32cubecli.cube

- Phase description: Install and troubleshoot STM32CubeCLI; discover commands; manage local and project bundles, dependencies, licenses, and downloads; configure environment overrides.
- Use this artifact: skill://cube-agentic-ai-cli-cube

## cube-agentic-ai-debug-dap@1.1.0

### dap-debug.environment-setup

- Phase description: Manage STM32Cube environment set-up for DAP debug
- Use this artifact: skill://cube-agentic-ai-cli-debug-dap-environment-setup, mcp://debugmcp
- Preconditions: VSCode usage
- Example invocation: "Check environment setup for STM32Cube DAP debug."

### dap-debug.debug-configuration

- Phase description: Manage STM32Cube DAP debug configuration.
- Use this artifact: skill://cube-agentic-ai-cli-debug-dap-configuration
- Preconditions: dap debug environment setup has been checked.
- Example invocation: "Create a STM32 DAP debug configuration for my project."

### dap-debug.debug-configuration-check

- Phase description: Manage STM32Cube DAP debug configuration check.
- Use this artifact: skill://cube-agentic-ai-cli-debug-dap-configuration-check
- Preconditions: dap debug environment setup has been checked.
- Example invocation: "Check STM32Cube DAP debug configuration."

### dap-debug.debug-launch

- Phase description: Manage STM32Cube DAP debug launch.
- Use this artifact: skill://cube-agentic-ai-cli-debug-dap-launch, mcp://debugmcp
- Preconditions: dap debug environment setup has been checked.
- Example invocation: "Launch STM32Cube DAP debug on connected STM32 board."

## cube-agentic-ai-errata-hunter@1.0.0

### errata-hunter.errata-lookup

- Phase description: Determine which published STM32 silicon errata apply to the part numbers and peripherals actually used in the project, and report the impact and workaround for each.
- Use this artifact: skill://cube-agentic-ai-erh-errata-lookup, mcp://stm32-errata-hunter
- Preconditions: The project exposes an identifiable STM32 part number (`.ioc` file, CMake/Makefile device symbol, or HAL headers), and the remote Errata Hunter MCP server is reachable.
- Verification hint: Every reported erratum must carry its source identifier and be tied to a peripheral that the project code actually configures.

## cube-agentic-ai-esw@1.1.0

### esw.examples-explorer
- Phase description: Efficient source-grounded STM32Cube example discovery and analysis.
- Use this artifact: skill://cube-agentic-ai-esw-examples-explorer, skill://cube-agentic-ai-esw-example-source-analyst

### esw.hal-ll-guidance
- Phase description: Evidence-grounded STM32 HAL2/LL guidance covering documented usage, static reference, and runtime behavior from validated ST documentation.
- Use this artifact: skill://cube-agentic-ai-esw-hal-ll-guidance-documented-usage, skill://cube-agentic-ai-esw-hal-ll-guidance-reference, skill://cube-agentic-ai-esw-hal-ll-guidance-runtime-model

### esw.environment-setup
- Phase description: Validate and prepare the bundle-local Python runtime and dependencies required by the HAL guidance.
- Use this artifact: skill://cube-agentic-ai-esw-environment-setup

### esw.application-code
- Phase description: Write, change, complete or plan STM32 application code that uses HAL2/LL.
- Preconditions: For full example- and guidance-backed code work, select `esw.examples-explorer` and `esw.hal-ll-guidance`; report evidence gaps if either is unavailable.
- Use this artifact: skill://cube-agentic-ai-esw-application-code

## cube-agentic-ai-mx2-skill@1.1.0

### mx2.create-or-configure-project

- Phase description: Create STM32CubeMX2 projects for a board or MCU, even from its series alone, and open and change existing .ioc2 projects: pins, peripherals, clocks, software parameters, middleware, utilities and components, with validation on request. Board and MCU text is resolved with `cube cube-agentic-ai-mx2-skill --resolve-board|--resolve-mcu`, which lists the supported targets of a series to choose from and reports a target without an STM32CubeMX2-compatible 2.x pack (board pack or DFP) as incompatible.
- Use this artifact: skill://cube-agentic-ai-mx2-create-or-configure-project, instruction://cube-agentic-ai-mx2-ioc2-guard

### mx2.generate-export

- Phase description: Generate or export a project, CMake and GCC by default or IAR (EWARM) or AC6 (Open-CMSIS) on request, and verify the generated artifacts in its output folder.
- Use this artifact: skill://cube-agentic-ai-mx2-generate-export
- Preconditions: A valid CubeMX2 project configuration and an explicit destination.

## cube-agentic-ai-programmer@1.0.0

### cubeprog.flash-program
- Phase description: Program a firmware image to an STM32 target — to internal flash or to external flash through an `.stldr` flash loader — on both TrustZone-enabled and non-TrustZone devices.
- Use this artifact: mcp://cubeprog, skill://cube-agentic-ai-prg-flash-program
- Preconditions: **No debug session is active** (a DAP/GDB session owns the ST-LINK exclusively — reload the image through the debugger instead); the user's request authorizes flashing an image already flashed or approved in this chat (same path and SHA-256) with no extra approval, repeats included; a new or changed image (e.g. after a rebuild) needs one blocking approval naming its path and SHA-256 (a yes given once before a change → regeneration → build sequence covers the image that sequence produces, so the user can approve before leaving; without it, the turn ends with the blocking approval and a pending-decision first line) — no digest is required from the user; the build that produced the image did not fail (assumed unless the conversation shows otherwise — never asked); a target is connected over SWD/JTAG (or bootloader interface); the firmware file path is accessible and uses a supported format — `.bin`/`.binary`, `.hex`, `.srec`/`.s19`, `.elf`/`.out`/`.axf`, plus an `.stldr` loader for external flash. A raw `.bin` without an explicit address falls back to the start address detected for the device family.
- Verification hint: Programming always verifies the image. The internal-flash tool does not reset or start by default; it starts the application only when `reset=run` or `reset=auto` is explicitly requested. Summarize the target and verification outcome without pasting raw CLI output.
- Example invocation: "Program app.hex to the connected STM32H7 over SWD."

### cubeprog.device-inspect
- Phase description: Discover connected STM32 probes/devices and read memory content.
- Use this artifact: mcp://cubeprog, skill://cube-agentic-ai-prg-device-inspect
- Coverage: probe enumeration (ST-LINK serials, USB DFU targets), 32-bit word reads from any memory address, resolved STM32CubeProgrammer CLI path and version
- Preconditions: At least one target/probe is connected.
- Example invocation: "List all connected STM32 boards and read 16 words at 0x08000100."

### cubeprog.erase
- Phase description: Erase STM32 flash — full-chip mass erase or specific sectors.
- Use this artifact: mcp://cubeprog, skill://cube-agentic-ai-prg-erase
- Coverage: full mass erase (default) and sector-range erase
- Preconditions: Target connected and no active debug session; device not locked at a protection level that blocks erase.
- Example invocation: "Mass-erase the connected STM32L4 before reflashing."

### cubeprog.option-bytes
- Phase description: Read, write, and enumerate STM32 option bytes (RDP, TrustZone, watchdog, boot, etc.).
- Use this artifact: mcp://cubeprog, skill://cube-agentic-ai-prg-option-bytes
- Coverage: live option-byte values, per-field write (`NAME=value`), and device-defined option-byte catalog
- Preconditions: Target connected; understand that some option-byte changes trigger a reset or are irreversible.
- Example invocation: "Show current option bytes, then set nBOOT0=1."

### cubeprog.security-lock
- Phase description: Lock STM32 devices via RDP regression with password (OEM1/OEM2).
- Use this artifact: mcp://cubeprog, skill://cube-agentic-ai-prg-security-lock
- Coverage: RDP level 1 lock (`-lockRDP1`, OEM1) and RDP level 2 lock (`-lockRDP2`, OEM2); reports whether the connected device supports RDP regression with password when no password is given
- Preconditions: Target(s) connected. A bare `port=SWD` locks every connected board; provide the password words (a single word is repeated to the count the device needs).
- Verification hint: Summarize the result for each board, including clear per-board errors for unsupported silicon.
- Example invocation: "Lock all connected boards at RDP level 1 with password 0x12345678."

### cubeprog.docs
- Phase description: Search the local STM32CubeProgrammer knowledge base for CLI usage, interfaces, troubleshooting and security guidance.
- Use this artifact: mcp://cubeprog, skill://cube-agentic-ai-prg-docs-knowledge
- Coverage: overview, CLI reference, connection interfaces, programming guide (starting the application after programming with a separate, explicitly requested `--start` command; requests that cannot be executed as stated — a generic check comparing the request's expected effect and target board with what each operation actually does, independent of wording or language; MCP tools behaviour reference with the parameters, defaults and results of every tool), troubleshooting (including `DEV_CONNECT_ERR` caused by a probe held by an active debug/GDB session, the connection guard, and firmware that only starts after an unplug/replug due to the latched flash-empty boot state), security features (option-byte tools, `lock_chip` multi-board behaviour, RDP/OEM keys, high-risk option bytes), scope and supported hardware
- Example invocation: "How do I connect under reset with STM32_Programmer_CLI?"

## cube-agentic-ai-sidekick-kb@1.0.0

### sidekick-kb.knowledge-search
- Phase description: Search and retrieve approved STM32 Sidekick knowledge-base content with source provenance. Provides access to all supported data sources: official documentation, community articles, wiki, examples, and accepted solutions.
- Use this artifact: mcp://stm32-sidekick-kb, skill://cube-agentic-ai-skb-knowledge-search
- Context: The Sidekick service provides retrieval-grounded access to STM32 technical resources and community knowledge-base articles used by the STM32 Sidekick chatbot. Results may include citations and links to supporting sources. This is the bundle's sole deployable service and covers all supported source types.
- Preconditions: The host AI system can reach the remote MCP endpoint configured for `stm32-sidekick-kb`.
- Verification hint: If the endpoint is unavailable, report that retrieval could not be completed; do not fabricate or silently substitute an answer.
- After a successful search, offer a handoff only when a capability listed in
	`cube-agentic-ai-routing` addresses a clear remaining need. Explain why it may help
	and wait for the user's confirmation before invoking it. Do not recommend
	a handoff solely because another source type appears in the results.

## cube-agentic-ai-st-docs@1.1.0

### st-docs.source-discovery
- Phase description: Default entry point for requests to identify, find, or cite official ST documentation. Covers the STM32C5, STM32G5, and STM32H7 series (catalog coverage targets H7P). Use search --series C5, G5, or H7 to filter discovery before generic web search, model knowledge, document-topology guidance, or raw-asset retrieval.
- Use this artifact: skill://cube-agentic-ai-doc-source-discovery
- Verification hint: Report the connector result and any catalog limitation; do not silently substitute another source.
### st-docs.document-topology
- Phase description: After source discovery, explain which ST document classes are authoritative for a question and select the smallest sufficient set of complementary sources for the requested STM32 series or exact part.
- Use this artifact: skill://cube-agentic-ai-doc-document-topology
### st-docs.raw-asset-retrieval
- Phase description: After source discovery, retrieve an available official PDF or other raw asset when the user requests a direct URL, file, download, or document content.
- Use this artifact: skill://cube-agentic-ai-doc-raw-asset-retrieval
- Preconditions: Resolve the document identifier and available formats through source discovery first. Series filtering uses search --series; retrieval uses the document identifier and, when required, the exact RPN rather than a series selector.

## Second-choice proposal

Use after the selected service reports not found, not documented, unavailable, unconfirmed, or insufficient evidence; fails or times out; or the user says its answer is incomplete or wrong.

1. Report the outcome as returned. Do not invent workarounds or present unsourced solutions while any applicable installed source remains untried.
2. Propose the next untried source tier that covers the same information need, one source at a time:
   - STM32 support-team knowledge base (Sidekick): Choose the installed Sidekick service whose source scope matches the unresolved need. Prefer broad knowledge search unless the request specifically calls for an available source-specific search.
     - `sidekick-kb.knowledge-search`
   - Official ST documentation (ST Docs): Identify and cite the official ST document set that can answer the unresolved need.
     - `st-docs.source-discovery`
3. Give a one-sentence reason and wait for user confirmation before invoking the proposed service.
4. If the confirmed service still cannot answer, propose the next untried source. After the listed tiers, offer other untried catalog services only when their phase descriptions match the need.
5. If the user declines, stop. After all applicable installed services have been tried without success, you may answer from LLM knowledge, clearly label it as unverified, and state that no installed service could confirm it.
6. If sources contradict each other, present each result with its source.

## User journeys

Before running a service listed below, load its journey skill and apply the journey step for that service, even when the request covers a single phase. Journeys keep separate requests consistent, for example creating a project in one request and generating or building it in a later one.

- skill://cube-agentic-ai-user-journey-mx2-cmake-build: Keeps STM32CubeMX2 project creation, CMake generation, VS Code cubification, build, and debug consistent across separate requests. Applies to: `mx2.create-or-configure-project`, `mx2.generate-export`, `dap-debug.environment-setup`, `build.environment-setup`, `build.build-launch`, `dap-debug.debug-configuration`, `dap-debug.debug-configuration-check`, `dap-debug.debug-launch`.
