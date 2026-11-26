---
name: cube-agentic-ai-esw-hal-ll-guidance-reference
description: "Reference facts for STM32 HAL2/LL, from ST's validated docs: API declarations, parameters, return values; types, constants, macros; which HAL/LL drivers or APIs exist on a target or device; register/field-to-API mappings, even when asked as 'how do I use register X'. Use when the main ask is what something is, accepts, or maps to. Not for setup sequences or post-call behavior; not for HAL1, build, or debug issues."
compatibility: Requires Python 3.10+ and the shared connector script with its source manifest beside the bundle.
license: LICENSE.md
---
# HAL/LL Reference

Answer from ST's validated HAL2/LL documentation for the user's target: API
contracts, types, constants, macros, driver availability, and register-to-API
mappings. The lookup script resolves the target, checks availability per
device, and extracts the documented definitions; you choose the command and
write the answer. If the documentation does not cover part of the question, say
so. Never fill gaps from generic STM32, HAL1, or reference-manual memory.

## Scope

- Use for what an API, type, member, constant, or macro is; its declaration,
  parameters, return values, and accepted values; whether a driver or API
  exists on a target or device; and which APIs access a register, field, or
  register feature.
- On the first question of a conversation, route a question that is only about
  how to use or sequence APIs to
  `cube-agentic-ai-esw-hal-ll-guidance-documented-usage`, and post-call or event
  behavior to `cube-agentic-ai-esw-hal-ll-guidance-runtime-model`.
- Once this skill is loaded, answer every part of the question and its
  follow-ups here, including "how do I use it", with the commands below. Do not
  load another HAL/LL guidance skill.
- Out of scope: application code review, board bring-up, builds, and debugging.

Treat a message as a follow-up only when it unambiguously continues the same
peripheral or API. A newly named peripheral starts a new request unless the
developer explicitly asks to reuse the earlier context. Do not reuse a prior
transfer mode, including DMA, interrupt, or polling, for that new request.

## Run a lookup

Run each lookup from the workspace root through the result supervisor:

```powershell
cube cube-agentic-ai-esw --run-with-feedback -- cube cube-agentic-ai-esw --hal-lookup <command> --target <target> --peripheral <PERIPHERAL> <options>
```

- The supervisor prints one JSON object; `status.exit_code` is `0` when the
  lookup ran. Treat this JSON as machine-readable evidence, not as the
  user-facing answer.
- Read the lookup result from `result.inline`. When `result.inline_complete` is
  `false`, read `result.artifact_path` once, from `result.locator.line_start`
  to `line_end`, with the file-reading tool. Never rerun a lookup to recover
  its output, and do not pipe or redirect it.
- Bundled HAL/LL guidance supports STM32C5, STM32G5, and STM32H7P. Use an explicit target alias
  from the bundled manifest, for example `C5` or `STM32C542xx`. Keep the
  user's target; do not substitute another series. Write the peripheral in
  uppercase (`CRC`, `FLASH`, `USART`). For commands that take a
  layer, write `hal` or `ll`. API lookups may omit `--layer` when the symbol
  starts with `HAL_` or `LL_`; availability has a separate default below.
- Keep the order of the block: `<command>`, `--target`, `--peripheral`, then
  the options from the table.
- If a lookup fails, report its error message in one sentence and continue with
  the other requests.

## Choose the command

| Question                                                                                    | `<command>` and `<options>`                                                                                               |
| ------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| Which HAL/LL drivers a peripheral has, or whether an LL driver exists                       | `availability --layer <layer>` for one layer; `availability` for both, with one `--peripheral` per peripheral asked about |
| Which register or field an API accesses, or which APIs access a register, field, or feature | `mapping` with `--register <REG>`, `--field <FIELD>`, or `--contains "<feature words>"`                                   |
| Declaration, parameters, return values, or device availability of an API                    | `reference --layer <layer> --kind function --symbol <API>`                                                                |
| A type, constant, or macro                                                                  | `reference --layer <layer> --kind <kind> --symbol <name>`, with kind `type`, `constant`, or `macro`                       |
| The exact name is unknown, or the names around a topic                                      | `symbols --contains <name-fragment>`; add `--layer <layer>` or `--kind <kind>` only to narrow                             |
| How to use an API, within the question or as a follow-up                                    | `usage --layer <layer> --focus-symbol <API>`                                                                              |

- Look up several names of one kind with repeated `--symbol`; without
  `--layer`, each name's `HAL_`/`LL_` prefix sets its layer.
- For `availability`, pass `--layer ll` or `--layer hal` when the user asks
  about that layer. Omit `--layer` only for a both-layer or unspecified-layer
  driver question; omission returns both, not HAL by default. The filter
  limits the verdict and returned evidence before they enter model context.
- Driver availability does not establish whether a named API exists on a
  device. For an API question, use `reference` (or `symbols` to find its name)
  with its HAL/LL layer; do not substitute `availability`.
- `--target` takes a registered series alias or documented device-group alias.
  For availability on one device group, pass its documented alias. Catalog
  package titles are metadata, and board names are not accepted targets; do
  not infer either kind of alias from a prefix or suffix.
- `--peripheral` names the main peripheral. A supporting driver or mode goes
  in `--contains` (`usage` or `symbols`); each independent peripheral gets its own
  lookup, answered in the order asked.
- A requested behavior can depend on an API or peripheral the request does not
  name, for example a trigger, wake, or completion source. Identify every
  dependency before running lookups, give each its own lookup, and say if one
  could not be checked.
- When the user describes an API in words (for example "the CRC Calculate
  API"), try the likely exact name (`HAL_CRC_Calculate`) with `reference`. A
  miss returns `reason.code: symbol_not_found` with `candidates`; rerun once
  with the matching candidate.
- For `mapping`, pass `--register` or `--field` only with names the user or a
  result gave; otherwise pass the user's feature words with `--contains` (for
  example `--contains "independent data"` or `--contains "wait states"`).
- Answer a follow-up from an earlier result when that result already states the
  fact, and say which result it came from. Run a new lookup only for missing
  facts.

## Read the result

- `summary`, when present, is the verdict for the target. Lead with it, keeping
  every API, driver, and device name.
- `availability`: `overview_cells` holds the documentation overview cell per
  layer (for example `HAL UART / HAL USART / HAL SMARTCARD` or `LL LPUART`).
  Quote the driver names exactly as written there. `layers` gives `available`
  or `not_available` per layer, or `not_checked` when a lookup step could not
  run. With `--layer`, only that layer is returned; do not infer the other
  layer.
- `mapping`: `ll.rows` are documented reference-manual-to-LL cross-reference
  rows (`register`, `field`, `functions`). `hal.candidates` are HAL functions
  matched by name or description (`match`), with `declaration` and `brief`;
  they are not a documented register mapping. Present a candidate as the HAL
  access API when its `brief` names the register or feature, otherwise as a
  probable match. `query.matched_as` means the user's words were matched
  through that documented term; say so.
- `reference`: `evidence.definition` holds `declaration`, `brief`,
  `parameters`, `return_values`, `notes`, and `source`; quote the declaration
  exactly. When the symbol is not on the requested device, `reason.code` is
  `symbol_not_listed_for_device` or `device_tab_absent`, `api_checks` lists
  the `available_on` devices, and `documented_definition` gives the contract
  documented for them.
- Outcomes are `available`, `not_available` (state it and name the
  `available_on` devices), `device_dependent` (with `available_on` and
  `not_available_on`), and `not_checked` (a lookup step could not run; name it).
- `coverage: partial`: name what `gaps` says could not be checked.
- `usage`: `evidence.sequence` is the documented call order (`order`, `phase`,
  and `call` for an API or `action` for another step), and `focus_definition`
  is the focus API's contract. `applicability` covers every API of the section
  and never prevents presenting the sequence; flag the APIs in `api_checks`.

## Answer

- Lead with the verdict, keeping the outcome words of `summary` or `layers`
  (available, not available, device-dependent) and naming the layer as the
  user did (for example HAL2), then exactly what was asked:
  - Contract: the exact declaration, each parameter and return value with its
    type and documented description, then documented notes.
  - Availability: the drivers per layer, quoted from the overview cells, or yes
    or no for the device with the devices where the API exists.
  - Mapping: the register and field, the LL functions, and the HAL functions
    with their declarations.
  - Usage: the documented steps before and after the API as a short numbered
    list.
- Cite the `source` URL of each definition, row, or section verbatim.
- Do not add behavior, values, or register details that the result does not
  state.

## Peripheral not documented

When `summary` says a requested peripheral is not listed, answer that request in one or two
sentences from `summary`: the peripheral is not listed in the target's HAL/LL
drivers documentation, so no documented driver exists. Name no API, not even one
from the question, and do not describe the peripheral, its driver layers,
features, configuration, timing, clocks, interrupts, DMA, or callbacks. You may
suggest checking the target name.
