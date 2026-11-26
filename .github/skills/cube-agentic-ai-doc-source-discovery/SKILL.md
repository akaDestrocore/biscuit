---
name: cube-agentic-ai-doc-source-discovery
description: Default entry point for requests to identify, find, or cite official ST documentation before using other documentation services or sources.
license: LICENSE.md
---
# Source Discovery Skill

## Purpose

Identify the official ST document (DS, RM, ES, AN, UM, PM, TN, RN) that answers a request, with its revision and official location, before any technical answer or asset retrieval. All published catalog entries are validated.

This skill only covers documents published on st.com. It is not the Sidekick knowledge base context and never searches customer support knowledge-base content.

Work only through the CLI. The document catalog and the official-source configuration are private to the installed bundle and are not in the project: never look for, open or edit them.

STM32C5, STM32G5, and STM32H7 are series. Filter with `--series C5`,
`--series G5`, or `--series H7`. H7P coverage uses the `STM32H7` series key,
so `--series H7P` is not a substitute for `--series H7`.

## Commands

Always call the installed bundle with the `cube` prefix and follow [Running the CLI](#running-the-cli). Every command prints JSON.

| Command | Use it to |
| --- | --- |
| `cube cube-agentic-ai-st-docs find --doc-id <ID>` | Get one document by identifier. |
| `cube cube-agentic-ai-st-docs search [--rpn <part>] [--series <s>] [--type <t>] [--product-line <p>] [--query <text>] [--no-strict] [--group-rpns]` | Find candidate documents matching every filter, ranked by `score`. |
| `cube cube-agentic-ai-st-docs official-lookup [--doc-id <ID>] [same filters as search]` | Get the configured official st.com location of a document or of the matches. |
| `cube cube-agentic-ai-st-docs list` | List the whole catalog; prefer `search`. |

## Running the CLI

These rules apply to every `cube cube-agentic-ai-st-docs` command, including those of the raw-asset-retrieval skill.

- **Shell.** Identify the active terminal shell once per session from its prompt or first output: Bash, Zsh (default on macOS) or PowerShell (Windows). The command line is the same in all three; only the shell syntax around it differs. Never send PowerShell syntax to Bash or Zsh, or the reverse.
- **Quoting.** Put every value that contains a space, a backslash or a shell character in single quotes: `--query 'pinout table'`, `--section 'Timers and watchdogs'`, `--file 'C:\Users\me\...\index.md'`. Single quotes are literal in Bash, Zsh and PowerShell; double quotes expand `$` (and the backtick in PowerShell). Choose search keys without a single quote.
- **One command per call.** Send one command per terminal call, on a single line: no line continuations, here-docs, timing wrappers, or chains of several `cube` calls.
- **Read the output as is.** Read the JSON from the command output; do not pipe it through `jq`, `rg`, `grep`, `Select-String` or `ConvertFrom-Json`, which may be missing or alter it. A non-zero exit code always comes with an error object: handle it from that object, and do not re-raise the code (no `exit $LASTEXITCODE`).
- **Concise output.** Every command prints a concise result by default: only the fields needed for the next step. Add `--full` (accepted by every command) only when you need a field the concise result leaves out, such as per-RPN asset URLs, product lines, or paging offsets. Never add it to a list or a search.
- **Grouped part numbers (opt-in).** `--group-rpns` (on `list`, `search`, `find`, `official-lookup`) writes `rpns` grouped by prefix: `STM32C562{CE,RE}` stands for `STM32C562CE` and `STM32C562RE`. The output is shorter, but every group must be expanded by you. Leave it off by default. Decide before the call:
  - Add it only for a series-wide inventory (`list`, or `search --series` without `--type` or `--rpn`), whose result is otherwise long enough to be written to a file and read in several passes.
  - Do not add it when the user asked for part numbers, or when the part numbers go to another tool, connector or file.
  - When you add it, expand every group to full part numbers before showing one to the user or passing one to `--rpn` or another tool; never pass a group.
  - When you cannot tell whether the shorter output is worth it, ask the user once whether to list the documents with grouped part numbers (shorter) or full part numbers (longer), then follow the answer.
- **Help.** The options are listed here. Run `<command> --help` only after `INVALID_ARGUMENT` or `UNKNOWN_COMMAND`, not before every call.
- **Waiting.** Catalog commands and `read` answer within seconds. `download` can wait up to 2 minutes for another session and then transfer for up to 10 minutes. If a call is still running, wait once more, then report its state to the user instead of waiting silently. Never start a second `download` of the same document while one runs.
- **Files.** To check that a returned `localPath` exists, use the editor's file tools, not a separate terminal call.

## Workflow

Shortest path for part-specific facts: `search --rpn <part>` (the datasheet
and errata of that part), then `download` and `read` from the raw-asset-retrieval
skill. Discover any additional document independently by type, series, and
topic, and verify its device coverage before retrieval. Do not start with a
broad series inventory when an exact-part search can answer the request.

Inventory ("which documents exist for STM32C5?"): run one `search --series <series>`, add `--type <t>` only when the user asked for one type. Report `count` and `byType` first, then the documents. If you could not read every entry of `results`, say how many are missing; never present a partial list as complete. Flag the documents with `rpnRequired: true` (the datasheets): say that reading one needs a part number, and in the same reply ask which part the user is interested in, so a follow-up request can name it.

1. **Identify.** With a document identifier, run `find`. Otherwise run `search`.
  A document must match every filter you pass (`--rpn`, `--series`, `--type`,
  `--product-line`, `--query`), so each filter narrows the list;
  the list is ranked by `score`. Use `--rpn <part>` for exact-part discovery,
  typically Datasheets and Errata Sheets. For Reference Manuals and shared
  Application Notes, search by `--series`, `--type`, and topic without an RPN
  filter, then verify applicability to the requested part. Keep that part
  as context: an empty RPN list is not proof that the document is irrelevant.
  Add `--no-strict` only when a strict search finds nothing and you want
  partial matches; it never relaxes the exact RPN filter. `--query` matches
  one keyword or phrase as a whole (`ADC`, `pinout`, `errata`); do not pass a sentence.
2. **Choose.** Pick the result whose type and coverage match the question. When several document classes are needed, hand over to the document-topology skill. Keep the chosen document object: the next skill does not need a second `find`. When the chosen document has `rpnRequired: true` and the user gave no part number, ask for it now, offering its `rpns`, without any tool call first. Match a short answer such as `RE` against those `rpns` (`STM32C562RE`) instead of searching again.
3. **Keep the source.** Catalog entries can be cited. Lookup URLs are pages
  listing documents, not download URLs. `lookupUrls` maps pages to document
  IDs and can contain pages for several series even when the search selects
  one. Cite the page relevant to the requested series and chosen document.
  When that mapping is unclear, use `find` for the chosen document to obtain
  `lookupUrlsBySeries`; this obtains source metadata, not extra validation.
  In `find`, use `lookupUrl` when applicable. It can be `null`; then use the
  relevant `lookupUrlsBySeries` entry. That map can also exist for a
  single-series document. A missing series lookup location is a coverage
  gap, not an unvalidated entry. Do not invent a location, substitute another
  series's page, or run extra calls merely to validate a published entry.
4. **Extend.** Discover each additional document only when the task needs it.
  For a Reference Manual, use `search --series <series> --type RM` without
  `--rpn`, then verify the candidate's documented device group. For Errata
  Sheets, use `search --rpn <part> --type ES` when the part is known. For
  Application Notes, use `search --series <series> --type AN` with a relevant
  `--query` when needed. Use only returned document IDs; do not infer IDs or
  applicability from the series alone. Report a catalog gap when no suitable
  document is found.
5. **Hand over.** Report the document. For its content, a file or a direct URL, continue with the raw-asset-retrieval skill using the same `documentId` and part number.

## Returned fields

`list` and `search` return `count`, `byType` (documents per type), `lookupUrls` (official st.com page mapped to the identifiers it lists) and `results[]`, one document per entry:

| Field | Meaning |
| --- | --- |
| `documentId`, `documentType`, `title`, `revision` | Identity to report and cite. |
| `rpns` | Exact part numbers listed for the document. With `--group-rpns`, grouped by prefix (`STM32C562{CE,RE}`); expand a group before any use. A list longer than 30 is replaced by `rpnCount`; `--rpn` still matches any of them. An empty list is excluded by an exact-RPN search, but does not establish that the document is irrelevant to the part. Use series/topic discovery and verify scope for shared documents. |
| `rpnRequired` | Present (`true`) when the document has part-specific variants: retrieval needs `--rpn` with one of `rpns`. |
| `score` | `search` only: relevance, highest first. It only orders results; it is not a confidence level. |

`find` returns one document with the fields above (except `score`) plus
`publicationDate`, `series`, `availableFormats` (formats `download` can fetch:
`PDF`, `HTML`, `MD`), `topics` (catalog keywords, when any), `lookupUrl` (the
document-level catalog URL when set, otherwise the unambiguous configured
series page, or `null`) and `lookupUrlsBySeries` (configured pages for the
document's series, including single-series documents; omitted when none is
configured). A multi-series document normally has `lookupUrl: null` unless a
document-level URL is set. Lookup pages are for attribution, not retrieval;
`resolve` and `download` use the separate asset URLs from the catalog.

`official-lookup` returns `localResults`
(list entries), series-labeled `officialLocations` (`series`, `lookupUrl`,
`searchUrl`) and `unconfiguredLookupSeries` when a matching series has no configured
source.

With `--full`, documents also carry `productLines`, `assets[]` (one entry per
variant with its URL per format) and `sourceGrounding`, including
`lookupUrlsBySeries` where applicable.

## Troubleshooting

Failures print `{ "error": "<CODE>", "message": "...", ... }` with a non-zero exit code.

| Error | Meaning | What to do |
| --- | --- | --- |
| `DOCUMENT_NOT_FOUND` | The identifier is not in the catalog. | Check the spelling, then `search` by part number or series. Do not invent the document. |
| `NO_LOCAL_DOCUMENT_MATCH` | No document matches every filter, or no document lists the `--rpn` part. | Check the part number and drop the least certain filter (for example `--query`), or add `--no-strict` for partial matches. `--no-strict` never relaxes `--rpn`. For an RM or shared AN, search by series/type/topic without the RPN filter and verify device scope. If still nothing, report the catalog gap. |
| `MISSING_DOC_ID` | `--doc-id` is missing. | Add it. |
| `INVALID_ARGUMENT` | Unknown option, option without its value, or an extra word, named in `argument`. An extra word is usually an unquoted value split by the shell. | Correct the call from `usage`; quote values with spaces. |
| `UNKNOWN_COMMAND` | The command name is wrong. | Use a command from the table above. |
| `CATALOG_NOT_FOUND`, `CATALOG_MALFORMED`, `CATALOG_INVALID`, `CATALOG_SCHEMA_NOT_FOUND`, `CATALOG_VERSION_UNSUPPORTED`, `OFFICIAL_SOURCES_INVALID` | The installed bundle is damaged or mismatched. | Stop and ask the user to reinstall or update the connector bundle. |

An empty `officialLocations` is not an error: report that no official lookup
location is configured for the requested series. For multi-series matches, use
each returned location only for its labeled series and report any
`unconfiguredLookupSeries`; never substitute another series's page.

## Guardrails

- Do not invent document identifiers, revisions or URLs.
- All catalog entries are validated; do not request or report a per-entry validation status.
- Present `lookupUrl` as the page where the document is listed, never as the document itself.
- Keep catalog metadata and official st.com locations distinct in the answer.
