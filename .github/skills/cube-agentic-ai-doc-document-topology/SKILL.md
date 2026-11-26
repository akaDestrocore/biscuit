---
name: cube-agentic-ai-doc-document-topology
description: Use after source discovery to explain ST document types and select the smallest sufficient set of complementary documents for a technical task.
license: LICENSE.md
---
# Document Topology and Set Navigation Skill

## Purpose

Explain which official ST document classes are authoritative for a question, and select and order a minimal set when the task needs complementary sources.

## Required Reference

Read `document-topology.md` before recommending document classes. This reference is the single source of truth for each class's expected content. Do not duplicate or override its class descriptions from memory.

## Routing

- Run after source discovery. Use the discovery results to ground recommendations in available document identifiers and formats.
- When discovery needs a series filter, use `search --series <series>` (C5, G5, or H7). H7P catalog coverage uses the H7 series key; do not infer coverage from the series name alone.
- Pick the first class with the *Question routing* table of `document-topology.md`. A question about one specific part (which peripherals it has, how many instances, memory, packages, pinout) starts with the Datasheet of that part, not the Reference Manual. An RM covers its documented device group, potentially a subset of a series; verify its scope against the requested part. RM0533 covers H7P devices, not every H7 device.
- Discover each additional document independently. For a Reference Manual, use `search --series <series> --type RM` without `--rpn`, then verify its documented device group. Use exact-part discovery for Errata Sheets and series/topic discovery for Application Notes. Select only document IDs returned by discovery; report a gap when no suitable document is found.
- For a single-document lookup, explain the relevant class and use the discovered source; do not expand the request into a multi-document workflow unnecessarily.
- For implementation guidance, include Application Notes when available. For known limitations or workarounds, include the Errata Sheet when available.
- Select only complementary classes needed to answer the task. Do not claim that a document exists, is available, or covers a detail unless source-discovery results support that claim.
- Use raw-asset retrieval only when the user needs the document content, a file, or a direct asset URL.

## Expected Output

Return:

- the document class or classes, in recommended retrieval order
- why each class is relevant to the question
- available document identifiers and formats from source discovery, when present
- whether raw assets are needed and the next action: source discovery or raw-asset retrieval

If the available discovery results do not establish a suitable source, state what is missing instead of guessing.
