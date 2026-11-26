# STM32 Errata Hunter — MCP Server Contract

Reference for agents using the `stm32-errata-hunter` MCP server.

## Server

| Field          | Value                                             |
| -------------- | ------------------------------------------------- |
| Config key     | `stm32-errata-hunter` (in the project `mcp.json`) |
| Transport      | Streamable HTTP, single route `/`                 |
| Protocol       | Model Context Protocol (JSON-RPC 2.0)             |
| Authentication | None required from the client                     |

The server is reached through an API gateway. Take the endpoint URL from the deployed project MCP
configuration, never from memory.

## Tool: `retrieve_errata_by_list_peripheral`

Retrieves hardware errata for one STM32 part number and a set of peripheral instances, including
the device core (term `Core`) and system-level errata (term `System`).

### Arguments

| Argument                | Type       | Required | Notes                                                                                                                                                                                                                                       |
| ----------------------- | ---------- | -------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `part_number_or_series` | `string`   | yes      | An exact ordering code (e.g. `STM32U575AGI6`) or an STM32 series name (e.g. `STM32C5`, `STM32L4+`), 1 to 64 characters, letters, digits and `+` only. Recognized the same way, without a dedicated invitation to supply one over the other. |
| `list_peripheral`       | `string[]` | no       | Peripheral terms, each 1 to 64 characters among letters, digits, `_`, `-`, `*` and `?`, **max 100 items**. Omit or pass `[]` for every peripheral of the part. Ignored when the input resolves to a series.                                 |

Each entry in `list_peripheral` may be an exact instance name (e.g. `SPI2`), a peripheral type
(e.g. `SPI`), a glob pattern using `*`/`?` (e.g. `*DMA*`), or `Core`/`System` for errata not tied to
a peripheral (e.g. Cortex-M MPU or fault behaviour) — matching is case-insensitive.

Send only these two arguments: the schema does not reject unknown properties, they are silently ignored.
A value that breaks the schema (bad character, term over 64 characters, more than 100 peripherals) is
refused with an error result whose text starts with `Input validation error:`.

```json
{
  "part_number_or_series": "STM32U575AGI6",
  "list_peripheral": ["SPI1", "SPI2"]
}
```

### Response

The result arrives as a single text content block whose `text` field is a **JSON string**. Parse it
before use. The parsed value is a response envelope.

**Exact part number match:**

```json
{
  "input_matched": true,
  "matched_part_numbers": ["STM32U575AGI6"],
  "matched_peripherals": ["SPI1", "SPI2"],
  "unmatched_terms": ["CANFD"],
  "results": [
    {
      "peripheral": {
        "uid": "Peripheral:STM32U5:SPI1",
        "labels": ["Peripheral", "STM32U5"],
        "properties": {
          "name": "SPI1",
          "series": "STM32U5",
          "peripheral_type": "SPI"
        }
      },
      "errata": [
        {
          "uid": "Erratum:STM32U5:ES0499:2.24.2 MODF flag cannot generate interrupt",
          "labels": ["Erratum", "STM32U5"],
          "properties": {
            "title": "2.24.2 MODF flag cannot generate interrupt",
            "description": "Mode fault detection results in disabling SPI. ...",
            "workaround": "To detect a mode fault event, poll the MODF flag by software.",
            "document_id": "ES0499",
            "permalink": "https://www.st.com/resource/en/errata_sheet/es0499-...pdf",
            "limitation_status": [{ "Rev. X": "A" }, { "Rev. W": "A" }]
          }
        }
      ]
    }
  ]
}
```

**Series match** (`part_number_or_series` recognized as an STM32 series rather than one exact part):

```json
{
  "input_matched": true,
  "matched_part_numbers": [
    "STM32C591CET6",
    "STM32C591CGT6",
    "... every part in the series"
  ],
  "matched_peripherals": [],
  "unmatched_terms": [],
  "results": []
}
```

- `input_matched: false` means neither an exact part number nor a series name is recognized by
  the errata database. When this happens, `matched_part_numbers`, `matched_peripherals`, and
  `results` are all empty.
- `matched_part_numbers` lists the resolved candidate(s): exactly one entry (the input itself)
  for an exact part number, every part number belonging to the series for a series match.
- `matched_peripherals` and `unmatched_terms` are both empty whenever `matched_part_numbers`
  does not contain exactly one entry — no peripheral resolution is attempted in that case, by
  design, not because of a lookup failure.
- `matched_peripherals` lists the actual peripheral instance names resolved from `list_peripheral`
  (a type or glob term can resolve to more than one instance).
- `unmatched_terms` lists entries from `list_peripheral` that matched no instance, type, or pattern
  for this part — report them separately from a matched peripheral that legitimately has no errata.
- `properties` is an open key/value map — its keys vary by erratum. Read defensively and report the
  fields that are present rather than assuming a fixed set. When `document_id` and `permalink` are
  present, always cite them.

### `limitation_status` code legend — read this before reporting applicability

`limitation_status` is a list of one-entry maps, each mapping a silicon revision (e.g. `"Rev. X"`)
to a single-character applicability code:

| Code | Meaning                                                                       |
| ---- | ----------------------------------------------------------------------------- |
| `A`  | Limitation **applicable** on this revision. Workaround **available**.         |
| `N`  | Limitation **applicable** on this revision. **No** workaround available.      |
| `P`  | Limitation **applicable** on this revision. **Partial** workaround available. |
| `-`  | Limitation **not applicable** on this revision.                               |

`N` still means the limitation applies with no fix — it is not a synonym for "not applicable".
Only `-` means not applicable. Never collapse `N`/`P` into `-` when reporting per-revision findings.

## Prompt: `stm32_errata_analysis`

A static system prompt (no arguments) describing the same analysis workflow. Optional: it is a
convenience for agentic clients, not a required step before calling the tool.

## Resources

None. The server declares no `resources` capability, so `resources/list` answers JSON-RPC error `-32601`
(Method not found); do not call it.

## Handling failures

| Situation                                      | Expected agent behaviour                                                                            |
| ---------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| Server unreachable or times out                | Report the outage and stop; do not answer from recalled knowledge                                   |
| Empty `errata` array on a matched peripheral   | State that no erratum is recorded for that peripheral                                               |
| `input_matched: false`                         | Check `input_matched`, not an empty array; ask the user to confirm the ordering code or series name |
| `matched_part_numbers` has more than one entry | Ask the user to pick one exact part number from the list, then re-call with that value              |
| A term in `unmatched_terms`                    | Report that specific instance/type/pattern found nothing for this part                              |
| More than 100 peripherals detected             | Split into several calls, each within the limit                                                     |
