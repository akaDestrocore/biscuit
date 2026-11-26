---
name: cube-agentic-ai-erh-errata-lookup
description: Use this skill to find the silicon errata (documented hardware defects and their workarounds) that apply to an STM32 project, and to report only the ones that matter for the code actually written. Use first when the user asks about errata, silicon bugs, documented hardware limitations, or suspected errata for an STM32 device, whether they concern a peripheral or the device core (for example Cortex-M fault priority, MPU, or unaligned access behaviour) or the device system features; reports unexplained misbehaviour and wants to rule out a silicon defect; a project or driver review must confirm required errata workarounds are applied; or a part number or device revision is being selected or changed.
license: see LICENSE.md
---
# STM32 Errata Lookup Skill

## Purpose

Use this skill to find the silicon errata (documented hardware defects and their workarounds) that
apply to an STM32 project, and to report only the ones that matter for the code actually written.

Errata data is served by the remote **STM32 Errata Hunter** MCP server, declared as
`stm32-errata-hunter` in the project MCP configuration.

## Use When

- The user asks about errata, silicon bugs, documented hardware limitations, or suspected errata for an STM32 device, including device core or system behaviour (for example Cortex-M fault priority, MPU, or unaligned access).
- The user reports unexplained misbehaviour and wants to rule out a silicon defect.
- A project or driver review must confirm that required errata workarounds are applied.
- A part number or device revision is being selected or changed.

## Workflow

### Step 0 — Determine which workflow applies, before reading anything or calling any tool

Two situations are possible:

- **Selection mode**: the user already has specific MCU part number(s) and/or peripherals in mind.
  No project needs to exist for this.
- **Analysis mode**: an STM32 project exists and its MCU/peripherals should be discovered from the
  workspace.

If earlier messages in this conversation already make it clear which situation applies, proceed
directly in that mode. **Otherwise, ask the user first, before scanning any file:**

> "Do you want errata info for a specific MCU and peripherals you already have in mind, or should I
> look for an STM32 project in your workspace and detect the MCU and peripherals used?"

Asking first avoids scanning a workspace that may contain no valid STM32 project at all.

### Handling unmatched peripheral terms (both modes)

Apply this escalation whenever a tool response's `unmatched_terms` is non-empty (ignoring `Core`
and `System`, see **Device core or system errata (both modes)**), before reporting any term as not
found:

1. Retry once, sending only the still-unmatched terms relaxed to a glob anchored on both sides
   (e.g. `SPI2` → `*SPI*`, `USB` → `*USB*`). Do not re-send terms that already matched.
2. If `unmatched_terms` is still non-empty after that retry, make one final call with
   `list_peripheral` omitted (or `[]`) to retrieve every peripheral and erratum recorded for the
   part number.
3. In that final response, check `matched_peripherals` for a name that plausibly corresponds to
   each still-unmatched term (case-insensitive substring match). Report any such correspondence as
   **agent-inferred from the full peripheral catalogue**, not a tool-confirmed match for the
   originally requested term — the server never validated that specific term against that specific
   peripheral.
4. A term with no plausible correspondence even in the full peripheral list genuinely does not
   exist for this part; report it as such.
5. Never issue more than three calls per part number for this escalation: initial, relaxed retry,
   full fallback.

### Device core or system errata (both modes)

Errata not tied to a peripheral are queried with a dedicated term: `Core` for Cortex-M core behaviour
(fault priority, MPU, unaligned access, ...) and `System` for other system-level behaviour, e.g.
`list_peripheral: ["Core"]` or `list_peripheral: ["System"]`; no peripheral instance is needed. Add
the matching term to the list whenever the question concerns the device core or system-level
behaviour. In analysis mode, always append `Core` and `System` to the peripheral list found in
Step 1.

`Core` and `System` are exact terms: if either comes back in `unmatched_terms`, the part has no
errata recorded for it. Report that and do not apply **Handling unmatched peripheral terms** to it.

### Analysis-mode workflow

#### Step 0.4 — Confirm which project to analyze

If the workspace contains more than one candidate STM32 project (more than one `.ioc` file, or more
than one distinguishable build target such as separate `CMakeLists.txt`/`.cproject` files with
different device symbols), list the candidates found (file paths and, if already visible, detected
MCU) and ask the user which one to analyze. Do not proceed with detection until the project is
confirmed. If only one candidate exists, proceed as below without asking.

#### Step 0.5 — Confirm analysis scope

Ask whether to analyze the full workspace, just the current file, or a selection the user specifies.
Default to full workspace only if the user hasn't already indicated a scope earlier in the
conversation.

#### Step 1 — Establish the project context (mandatory before any tool call)

Never call the MCP tool before this step is complete. Collect:

1. **Part number** — the full ordering code, for example `STM32U575AGI6`. Look in:
   - `.ioc` files (STM32CubeMX project files)
   - `CMakeLists.txt` / `Makefile` device symbols such as `STM32U575xx`
   - HAL headers and linker scripts
   - `.mcu`, `.cproject`, or board definition files
2. **Peripheral instances** — the concrete instances the code configures, for example `SPI1`, `SPI2`,
   `USART1`, `TIM3`, `ADC1`, `DMA1`. Look in peripheral handle declarations, `MX_<PERIPH>_Init()`
   functions, and interrupt handlers.
3. **Where each peripheral is used** — keep file paths and line numbers so findings can be tied back
   to real code.

If the part number cannot be determined, ask the user for it instead of guessing.

#### Step 2 — Query the errata database

Call the MCP tool `retrieve_errata_by_list_peripheral` **once**, passing the part number and the full
list of peripheral instances found in step 1. Do not issue one call per peripheral. Peripheral terms
may also be a type (e.g. `SPI`) or a glob pattern (e.g. `*DMA*`) when a specific instance name is not
known; omit the list, or pass an empty list, only when the intent is genuinely "every peripheral of
this part" — always pass the full list found in step 1 when specific peripherals were identified.
If the response's `unmatched_terms` is non-empty, apply **Handling unmatched peripheral terms**
above before moving to Step 3. Apply **Device core or system errata (both modes)** above to the list
you pass.

The tool contract (arguments, limits, response shape) is described in
`EH1-errata-context.md`. Read it before parsing results.

#### Step 3 — Correlate with the code

For every erratum returned:

- Check whether the project uses the peripheral in the configuration the erratum describes
  (for example DMA in half-word mode, a specific clock source, a specific transfer size).
- Classify as **Applicable**, **Not applicable**, or **Needs confirmation** and justify the choice.
- When classifying as **Needs confirmation**, state exactly what information is missing (for
  example "can't tell if DMA half-word mode is active — the config value is computed at runtime")
  and ask whether the user wants to investigate that specific point further, or proceed with the
  finding flagged as uncertain.
- Discard errata whose triggering condition is clearly absent from the code.

#### Step 4 — Report

Report per affected peripheral:

- Peripheral instance
- Erratum identifier and title
- What goes wrong, in plain language
- Impact on this project, referencing the actual file and line
- Workaround, and whether it is already applied in the code
- Confidence: applicable / not applicable / needs confirmation

After presenting a finding's workaround, ask which of these the user wants, if anything: view the
workaround only, discuss how it could apply to this code, or draft a suggested change for review.
Never draft or apply a code change without that explicit choice.

If a peripheral was identified only through the full-catalogue fallback in **Handling unmatched
peripheral terms**, mark it clearly as agent-inferred, not tool-confirmed.

Close with the recommended actions ordered by severity.

List what could come next as options, not automatic actions: view the full errata sheet, check
another peripheral or part, get more detail on a specific finding, or discuss a workaround. Wait for
the user to choose one.

### Selection-mode workflow (no project — MCU/peripherals stated by the user)

#### Step 1 — Collect the screening input

- Ask for one or more candidate part numbers (exact ordering codes — never guess one).
- Ask which peripherals or peripheral types are intended. Map a stated category (e.g. "USB", "an
  SPI interface") to a glob pattern anchored on that name (e.g. `USB*`) rather than the bare name
  (e.g. `USB`) — with no project to check against, there is no way to confirm the exact type string
  the server stores, and a glob widens the match to every instance whose name starts with it.
- If the question concerns the device core or system-level behaviour (for example MPU or unaligned
  access) rather than a peripheral, no peripheral is needed: see **Device core or system errata (both
  modes)**.
- Do not read or modify any workspace file during this workflow.

#### Step 2 — Query the errata database

Call `retrieve_errata_by_list_peripheral` once per candidate part number, passing the peripheral
terms collected in Step 1, plus `Core` or `System` as described in **Device core or system errata
(both modes)** when the question concerns them. The tool contract is the same one described in
`EH1-errata-context.md`.
If a candidate resolves to more than one part number (`matched_part_numbers` has more than one
entry), it was recognized as an STM32 series rather than one exact part. Present the returned list
to the user and ask them to pick one exact part number before continuing to Step 3 for that
candidate — do not treat this as an error or an unmatched term.
If `unmatched_terms` is non-empty for a candidate, apply **Handling unmatched peripheral terms**
above for that candidate before reporting.

#### Step 3 — Report, per candidate

- Report each candidate separately: whether it is covered (`input_matched`), which stated
  peripherals actually resolved (`matched_peripherals`) versus were not recognised
  (`unmatched_terms`, after the escalation above), and the errata found for each matched peripheral,
  with its source citation.
- Do not rank or order the candidates against each other — present each one's findings and let the
  user decide.
- State plainly that these findings are less certain than analysis-mode findings: peripheral usage
  here is declared by the user, not observed in code.

## Rules

- Complete Step 0 before reading files or calling the MCP tool.
- In analysis mode, analyse the project before querying; never query with a guessed part number.
- In selection mode, ask for the candidate part number(s); never guess one, and never read or
  modify workspace files.
- Report only errata that are grounded in the tool response. Never invent an erratum, an identifier,
  or a workaround.
- Always keep the erratum identifier returned by the tool so the finding can be traced to its source
  errata sheet.
- Distinguish clearly between "this erratum exists for the device" and "this erratum affects your code"
  (analysis mode only — selection mode has no code to check against).
- A matched peripheral with an empty errata array is a valid answer — state it explicitly, not a
  reason to speculate.
- Read `limitation_status` per-revision codes carefully: `A` = applicable, workaround available;
  `N` = applicable, **no** workaround available; `P` = applicable, partial workaround available;
  `-` = not applicable. `N` is **not** "not applicable" — only `-` is. Never report an `N` or `P`
  revision as unaffected. See `EH1-errata-context.md` for the full legend.
- `input_matched: false` means neither the part number nor a series name is covered by the errata
  database — say so plainly and ask the user to confirm the ordering code, instead of reporting "no
  errata found".
- If `matched_part_numbers` has more than one entry, the supplied candidate was recognized as an
  STM32 series — present the list and ask the user to pick one exact part number before continuing.
- Never rank or order selection-mode candidates against each other.
- Escalate an unmatched peripheral term through relaxed globbing and, if still unmatched, a
  full-catalogue fallback query before reporting it as not found — never report `unmatched_terms`
  verbatim without attempting the escalation in **Handling unmatched peripheral terms**.
- Label a peripheral identified only through the full-catalogue fallback as agent-inferred, distinct
  from a tool-confirmed match.
- If the MCP server is unreachable, say so and stop. Do not fall back to recalled knowledge.
- The skill's role stops at presenting facts, evidence, and choices. Never silently choose a scope,
  a confidence level, a workaround, or a next step on the user's behalf — every such choice is
  stated as an explicit question or option.
