# ST Documentation Topology

STM32C5, STM32G5, and STM32H7 are MCU series. Use `search --series <series>`
for series-level discovery; use `--rpn` for an exact part. A series match does
not establish that a document covers every part in that series.

## Question routing

Choose the first document class from the kind of question. The class sections below describe each class.

| The question is about | Start with | Then, if needed |
| --- | --- | --- |
| One specific part: which peripherals it has, how many instances, memory sizes, packages, pinout, electrical limits | Datasheet (DS) | Reference Manual (RM) for how the peripheral works |
| How a peripheral works: registers, behavior, programming sequence | Reference Manual (RM) | Application Note (AN) for usage guidance |
| A silicon bug, limitation or workaround | Errata Sheet (ES) | RM or DS to confirm the affected feature |
| A design recommendation, a system-level how-to, or a migration | Application Note (AN) | RM |
| A tool, board or software package | User Manual (UM) | none |
| The CPU core, its instructions or programming constraints | Programming Manual (PM) | none |

A Reference Manual describes a documented group of devices, which may be only
part of a series, rather than one part number. Verify its scope against the
requested part: RM0533 covers H7P devices and must not be presented as
applicable to all H7 devices. It normally describes peripheral behavior
without establishing how many instances a given part has; that part-level
fact is in the Datasheet. The Reference Manual lists no part number in the
catalog, so `search --rpn` never returns it. Discover it with
`search --series <series> --type RM`, verify the candidate's documented device
group, and use the returned identifier for retrieval. Discover other needed
document classes separately rather than assuming a predefined document set.

## Reference Manual (RM)

Expected content:

- product architecture
- peripheral descriptions
- registers
- memory map
- functional behavior
- configuration details
- programming sequences

Use when the task requires register-level or peripheral-level authority.

## Datasheet (DS)

Expected content:

- product overview
- feature list
- ordering information
- pinout
- electrical characteristics
- package information
- operating conditions
- mechanical data

Use when the task requires product characteristics, pinout, package, or electrical limits.

## Errata Sheet (ES)

Expected content:

- known limitations
- affected revisions
- conditions of occurrence
- workarounds
- applicability constraints

Use when the task requires checking known issues, limitations, or workarounds.

## Application Note (AN)

Expected content:

- application guidance
- design recommendations
- implementation examples
- configuration sequences
- peripheral usage guidance
- practical system-level explanations

Use when the task requires implementation guidance or design recommendations.

## User Manual (UM)

Expected content:

- tool usage
- board usage
- software package usage
- workflow instructions
- step-by-step operational guidance

Use when the task requires instructions for tools, boards, packages, or workflows.

## Programming Manual (PM)

Expected content:

- core programming model
- architecture-level programming information
- instruction model
- programming constraints

Use when the task requires CPU/core/programming model authority.

## Technical Note (TN)

Expected content:

- focused technical clarification
- design notes
- recommendations
- specific topic explanations

Use when the task requires targeted technical explanation beyond a datasheet or reference manual.
