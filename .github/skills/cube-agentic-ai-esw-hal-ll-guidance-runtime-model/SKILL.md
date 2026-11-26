---
name: cube-agentic-ai-esw-hal-ll-guidance-runtime-model
description: "Runtime behavior of an STM32 HAL2/LL API or event, from ST's validated docs: state after a call, when or why a callback fires, IRQ/DMA completion, error and timeout paths. Use when the main ask is what happens after a call or event. Not for declarations, availability, or setup steps; not for diagnosing the user's firmware, board, or debug session."
license: LICENSE.md
---
# HAL/LL Runtime Model

The `runtime` lookup retrieves the trigger's documented contract and usage
sequence, candidate matches from a supplied pinned source tree, and explicit
gaps. Report the documented sequence as such, not as reconstructed source
control flow. Never fill a gap from generic STM32, HAL1, source-code memory,
or a nearby candidate match.

## Scope

- Use for one post-call effect, state transition, callback condition, error or
  timeout path, transfer outcome, or event-to-IRQ path. If the question names
  no API or event, ask for it.
- On the first question of a conversation, route declarations, parameters, and
  availability to `cube-agentic-ai-esw-hal-ll-guidance-reference`, and
  documented setup or call order to
  `cube-agentic-ai-esw-hal-ll-guidance-documented-usage`.
- Once this skill has answered, handle follow-ups on the same trigger here with
  the commands below. Do not load another HAL/LL guidance skill.
- Out of scope: diagnosing the user's firmware, hardware, or debug session.

Treat a message as a follow-up only when it unambiguously continues the same
peripheral or trigger. A newly named peripheral starts a new request unless the
developer explicitly asks to reuse the earlier context. Do not reuse a prior
transfer mode, including DMA, interrupt, or polling, for that new request.

## Run a lookup

Bundled HAL/LL guidance supports STM32C5, STM32G5, and STM32H7P. Use an explicit target alias
from the bundled manifest, for example `C5` or `STM32C542xx`. Keep the
user's target; do not substitute another series. Package titles are metadata
and board names are not lookup targets; do not infer aliases from identifier
length or prefixes.

Run each lookup from the workspace root through the result supervisor:

```powershell
cube cube-agentic-ai-esw --run-with-feedback -- cube cube-agentic-ai-esw --hal-lookup runtime --target <target> --peripheral <PERIPHERAL> --trigger <API-or-event>
```

- When an event relates to a named API, use that API as the trigger to retrieve
  its documented path. Otherwise quote the event as the user wrote it and add
  `--trigger-type event`; never invent an event identifier.
- Add `--layer hal` or `--layer ll` when the trigger has no `HAL_` or `LL_`
  prefix. If the result requests a driver, pass `--driver` with the user's
  named driver from `driver_candidates`, or ask which listed driver they mean.
- Add `--root <source-root> --repository <repository> --revision <commit>` only
  when the user supplies a pinned source tree; never invent a revision.
- For a follow-up, replace `runtime` and its trigger options in the same
  command with `reference --layer <layer> --kind function --symbol <API>` for a
  contract or device availability, with `usage --layer <layer>
  --focus-symbol <API>` for the documented call sequence, or with `symbols
  --contains <name-fragment>` for an exact name.
- When `usage_sections` lists documented use-case sections and no section
  matched the event, choose the section whose heading fits the question and
  follow `runtime` with `usage --view use_cases --section <id>` in the same
  command; ask the user if several fit.
- The supervisor prints one JSON object; `status.exit_code` is `0` when the
  lookup ran. Treat this JSON as machine-readable evidence, not as the
  user-facing answer.
- Read the lookup result from `result.inline`. When
  `result.inline_complete` is `false`, read `result.artifact_path` once, from
  `result.locator.line_start` to `line_end`, with the file-reading tool. Never
  rerun a lookup to recover its output, and do not pipe or redirect it.
- Write the target as the user did and the peripheral in uppercase. If a lookup
  fails, report its error message in one sentence and stop for that request.

## Read the result

- `status` summarizes retrieval, not the process: `candidate` means evidence
  was retrieved; `unavailable` means none was retrieved, not that the behavior
  is undocumented.
- `applicability`: whether the trigger exists on the target (`available`,
  `not_available`, `device_dependent`, or `not_checked`).
- `evidence`: items with `stage`, `provenance`, and `locator`. `documented` is
  the trigger's definition (`declaration`, `brief`, `parameters`,
  `return_values`); `candidate` is a source match that may be related.
- `documented_usage`: a source-linked excerpt and `evidence.sequence` when
  documented. Report its call order, IRQ handler, and callback only within
  the named section's mode and conditions. Honor its `applicability` and
  per-API `api_checks`; do not combine `alternatives` into one path.
- `gaps`: the runtime stages (`status_flag`, `interrupt_enable`, `irq`,
  `handler_guard`, `callback`, `outcome`) and stage-to-stage relationships that
  source analysis did not establish. These gaps do not invalidate the
  documented usage sequence; they are not proof that its handler or callback
  is unknown.

## Answer

- Write the response as concise, readable Markdown, never as raw JSON or a
  schema dump. Give each requested API or event its own heading. Present
  documented effects in a short ordered list when the documentation gives an
  order; then state separately what the evidence does not establish about the
  requested runtime behavior.
- Status: the trigger, the target, and whether the trigger is available there.
- Evidence: the documented contract and usage sequence with their source
  links, and source matches only when present, labeled as candidates.
- Gaps: in one or two sentences, the runtime behavior the question asks about
  that the evidence does not establish. Name only the gaps the question needs.
- Cite the documented source as a readable Markdown link, using the API or
  peripheral documentation title when available.
- Do not describe states, flags, interrupts, callbacks, timing, errors, or
  recovery beyond the retrieved documentation. Keep unsupported implementation
  details separate from the documented path.

## Peripheral not documented

When `summary` says the peripheral is not listed, answer in one or two
sentences from `summary`: the peripheral is not listed in the target's HAL/LL
drivers documentation, so no documented runtime behavior exists. Do not repeat
the trigger or any API name from the question, and do not describe the
peripheral, its driver layers, features, states, timing, clocks, interrupts,
DMA, or callbacks.
