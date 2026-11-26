---
name: cube-agentic-ai-esw-hal-ll-guidance-documented-usage
description: "Documented usage of an STM32 HAL2/LL peripheral, driver, or API, from ST's validated docs: init/de-init, configuration, prerequisites, call order, polling/IT/DMA operation, callback registration. Use when the main ask is what to call or configure, and in what order. Not for API contracts, driver availability, register mappings, or post-call behavior; not for HAL1, build, or debug issues."
license: LICENSE.md
---
# HAL/LL Documented Usage

Answer from ST's validated HAL2/LL documentation for the user's target. The
lookup script selects the documentation section, parses its call sequence, and
checks every API against the target; you choose the command and write the
answer. If the documentation does not cover part of the question, say so.
Never fill gaps from generic STM32, HAL1, or example-code memory.

## Scope

- Use for how to use a peripheral, driver, or named API: initialization,
  de-initialization, configuration, prerequisites, call order, operation,
  callback registration, and DMA or interrupt setup.
- On the first question of a conversation, route declarations, parameters,
  types, constants, availability, and register-to-API mappings to
  `cube-agentic-ai-esw-hal-ll-guidance-reference`, and post-call or event
  behavior to `cube-agentic-ai-esw-hal-ll-guidance-runtime-model`.
- Once this skill has answered, handle follow-ups on the same peripheral or API
  here with the follow-up commands below. Do not load another HAL/LL guidance
  skill.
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
  uppercase (`ADC`, `UART`), and the layer as `hal` or `ll`.
  For `usage` and `reference`, use the requested layer or the named API's
  `HAL_`/`LL_` prefix; default to `hal` only when neither names a layer.
  Availability has a separate both-layer default below.
- The catalog package title is descriptive metadata, not a `--target`; board
  names are not lookup targets. Do not infer aliases from a package or board
  name, or by stripping prefixes or suffixes from an identifier.
- Keep the order of the block: `<command>`, `--target`, `--peripheral`, then
  the options from the table.
- If a lookup fails, report its error message in one sentence and continue with
  the other requests.

## Choose the command

| Question | `<command>` and `<options>` |
| --- | --- |
| How to use a peripheral or driver in general, or list its documented usage | `usage --layer <layer>` |
| How to use a named API | `usage --layer <layer> --focus-symbol <API>` |
| A mode or operation of the main peripheral, or a supporting driver (for example DMA for XSPI), with no API named | `usage --layer <layer> --contains "<term>"`, with the main peripheral as `--peripheral` |
| A topic listed in `other_sections` or `alternatives` | `usage --layer <layer> --view <view> --section <id>` |
| Follow-up: is an API available on a device, or what are its parameters | `reference --layer <layer> --kind function --symbol <API>`, with the device as `--target` |
| Follow-up: the exact name of an API is unknown | `symbols --contains <name-fragment>` |
| Follow-up: which HAL/LL drivers a peripheral has | `availability --layer <layer>` for one layer; `availability` for both |

- For `availability`, pass `--layer ll` or `--layer hal` when the follow-up
  asks about that layer. Omit it for a both-layer or unspecified-layer driver
  question; omission returns both, not HAL by default. The result contains
  only the requested layer's verdict and evidence when a layer is selected.
- For a named API's availability, use `reference` with its HAL/LL layer and
  device target; a driver-level `availability` result is not an API verdict.
- Without `--view`, `usage` returns the driver's main How to Use section, and
  `other_sections` lists the page's other topics.
- With `--focus-symbol`, `usage` picks the section whose sequence calls the API
  and adds `focus_definition` (declaration, parameters, return values, notes)
  and `alternatives`. Do not add `--view` or `--section`.
- `--contains` selects the section for one mode or supporting driver; do not
  combine it with `--focus-symbol` or `--section`.
- Independent peripherals each get one lookup, in the same turn, answered in the
  order asked. Relate them only when asked: `usage --peripheral <A> --contains <B>`.
- A requested behavior can depend on a peripheral the request does not name,
  for example a trigger, wake, or completion source. Identify every peripheral
  it depends on before running lookups, give each its own lookup, and say if a
  dependency could not be checked.
- Copy section ids exactly from a result (`sections`, `other_sections`,
  `alternatives`), together with their view; never compose one.
- If `summary` asks for one `--driver` (the peripheral has several drivers, as
  I2C, SPI, or USART do), rerun with the driver that the question or the API
  prefix identifies; otherwise ask which one.
- `reason.code: manifest_link_unavailable` for `--layer ll` means the LL
  documentation has no usage guide. Say so and offer the LL reference instead;
  never translate HAL steps into LL.
- Answer a follow-up from an earlier result when that result already states the
  fact (for example a device verdict in `summary` or `api_checks`), and say
  which result it came from. Run a new lookup only for missing facts.

## Read the result

- `summary`: the verdict for the target. Lead with it, keeping every API and
  device name.
- `page_title` and `evidence.heading`: the documentation page and section to
  name in the answer.
- `evidence.text`: the section text. `text_truncated: true` means the end was
  cut; if the question needs that part, say it was not retrieved.
- `evidence.sequence`: the documented call order, parsed from the section's
  sequence diagram. Each step has `order`, `phase`, `flow` (caller -> callee),
  and either `call` (an API) or `action` (an application or hardware step),
  plus optional `detail` and `note`. Keep the order and repeated calls.
- `evidence.sequence_notes`: requirements and notes attached to the diagram.
- `api_checks`: the focus API and the APIs that are not available on the whole
  target, with `available_on` and `not_available_on`; `api_checks_omitted`
  counts any left out. `summary` groups every API of the section by outcome.
- `applicability` sums up all APIs of the section. `not_checked`,
  `device_dependent`, or `not_available` there never makes the section
  unusable: present the documented sequence and flag the affected APIs.
- A `not_available` result without `evidence` is final: the peripheral is not
  on the target. State `summary`, including where it is available.
- Names containing `XXX` or `xxx` stand for a family of APIs (for example
  `HAL_XXX_Start` for the mode-specific start calls).
- `coverage: partial`: name what `gaps` says could not be checked.
- Do not open `evidence.images`; `evidence.sequence` already holds the diagram
  content.

## Answer

1. One sentence with the target verdict from `summary`, keeping its outcome
   words (available, not available, device-dependent) and naming the layer as
   the user did (for example HAL2).
2. The documented steps as a numbered list, one short line per step: the exact
   API or action, its phase, and its documented purpose. For a named API, give
   the steps before it, the call with its parameters from `focus_definition`,
   and the steps after it. For a general question, cover initialization,
   configuration, operation, and stop or de-initialization as documented.
3. Documented prerequisites, notes, and warnings that apply.
4. APIs that are device-dependent or not available, with the devices.
5. The documentation page, section, and source link.

Answer only what was asked. Do not add code, register writes, parameter values,
or steps that the documentation does not show; code quoted in `evidence.text`
may be reused.

## Peripheral not documented

When `summary` says a requested peripheral is not listed, answer that request in one or two
sentences from `summary`: the peripheral is not listed in the target's HAL/LL
drivers documentation, so no documented usage exists. Name no API, not even one
from the question, and do not describe the peripheral, its driver layers,
features, configuration, timing, clocks, interrupts, DMA, or callbacks. You may
suggest checking the target name.
