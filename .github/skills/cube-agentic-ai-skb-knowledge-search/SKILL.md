---
name: cube-agentic-ai-skb-knowledge-search
description: Use when an agent needs to search or retrieve approved STM32 customer support knowledge-base content through the Sidekick MCP server. It gets data from the official STM32 Sidekick chatbot RAG.
license: LICENSE.md
---
# Sidekick Knowledge Search

Use this skill when an agent needs information from the approved STM32 Sidekick
knowledge base. The Sidekick chatbot provides retrieval-grounded answers from
STM32 technical resources and community knowledge-base articles, with citations
and links where available. This connector provides retrieval through the remote
`stm32-sidekick-kb` MCP server; it does not replace the host agent's reasoning
or answer-generation policy.

## Availability Preflight

- When Sidekick is needed, invoke the knowledge-search operation exposed by
	`stm32-sidekick-kb`; let the MCP host handle startup and connection for a
	configured server.
- Do not try to launch or configure the server with shell commands or
	unverified VS Code commands.
- If the server or operation is unavailable, or the call fails, report that
	Sidekick retrieval could not be completed. Do not substitute another source
	or imply that a Sidekick search was performed.

## Route

1. Turn the user's need into one focused query. Preserve exact STM32 part
   numbers, product families, document identifiers, and error symptoms.
2. Use the MCP server named `stm32-sidekick-kb` and select the available
	 knowledge-search operation exposed by that server (`kb_query`). Do not 
	 assume a tool name or invent a result when the server does not advertise one.
3. Request source provenance with the retrieved content whenever the server
	 supports that option.
4. Use the returned content only for the requested scope. Keep the source
	 identity, title or identifier, and relevant confidence or status fields.
5. Present retrieved facts separately from the agent's interpretation. Cite
	the Sidekick source metadata in the answer and state when the result is
	incomplete or ambiguous. For optional next steps, follow **Optional
	Post-Search Handoff** and **Follow-up and Engagement**.

## Query guidance

- Prefer specific queries over broad topic searches.
	[OK] "STM32L476 ADC timeout error with DMA"
	[OK] "STM32F1 bootloader configuration"
	[X] "STM32 help" (too vague)
- Include the STM32 family or exact part number when known. 
- When a family tag can narrow the search, call `kb_get_tags` to retrieve
	current tag IDs and labels, then pass the matching ID(s) to `kb_query`. If
	tag lookup is unavailable, omit the tag filter; do not guess IDs or rely on
	a hard-coded list.
- Before calling `kb_query`, check whether the request uniquely identifies the
  STM32 product or knowledge domain needed to answer it. If two or
  more plausible interpretations could lead to materially different results,
  ask one concise follow-up question and wait for the user's reply before
  searching. Do not use a broad KB query to guess which interpretation the
  user intended.
- Do not silently combine Sidekick results with official documentation,
	errata, examples, or general model knowledge as though they came from one
	source. Keep any such information clearly distinguished from the retrieved
	Sidekick evidence.

## Boundaries

- Treat Sidekick content as approved knowledge-base output, not as proof that
	a claim applies to the user's exact hardware or software configuration.
- Do not present unsupported, untraceable, or stale-looking content as a
	verified Sidekick fact.
- The Sidekick knowledge base includes content from these source types:
  - Official STM32 documentation
  - Wiki articles
  - STM32 Community articles
  - GitHub examples
  - STM32 Community accepted solutions
- The latest update date documented here is March 2026. Sources published or
	updated after that date may be missing or stale; do not assume when they will
	be added in a future update.
- Generating code is not supported by service.
- Do not expose content outside the visibility or access scope returned by the
	service.
- If the MCP server is unavailable, report that retrieval could not be
	completed. Do not provide alternative information as a substitute.

## Read-Only Scope

This skill is retrieval-and-response only. Do not create, modify, delete,
rename, or format files in the workspace or elsewhere. Do not run commands or
invoke tools that write files. Keep search results and the answer in the
conversation.

If the user requests a file change, explain that this skill only retrieves and
reports information; do not make the change as part of this skill.

## Optional Post-Search Handoff

Offer a handoff only when the user's stated goal has a concrete, relevant next
step beyond the Sidekick answer. Do not add a handoff merely because retrieval
is incomplete or because another action might be possible. When a handoff is
warranted, consult `cube-agentic-ai-routing` and leave all destination
selection to that skill. This skill must not identify, link to, or recommend
another connector, service, tool, or capability, and must not infer or select
a destination itself.

In the response, briefly explain why the next step may help and ask whether
the user wants to proceed. Wait for explicit confirmation before invoking the
route selected by `cube-agentic-ai-routing`.
If the user declines, finish with the Sidekick answer and its scope. If the
routing skill does not select a suitable route or is unavailable, do not
propose an alternative; follow **Follow-up and Engagement** without implying
that a handoff is available.

## Response format

Use the sections below only when Sidekick data was retrieved.
If no Sidekick data was retrieved, do not use these sections; state plainly that retrieval was not completed or returned no results, as applicable.

Structure answers with these sections:

### Summary

Give a direct, concise answer. If the request is ambiguous, state the interpretation
being answered.

### Detailed Explanation

Explain the relevant retrieved evidence and distinguish it from any interpretation.
Include qualifications such as applicability, availability, or incomplete results
when relevant.

### Sources

List the returned source title or file name and relevant page or section if available. Apply the
rules in **Source URLs** to decide whether to include a URL. Omit this section when
there are no sources to cite.

### Follow-up and Engagement

When the answer is complete, do not add a follow-up question just to continue
the conversation. When a specific clarification or next step would materially
improve the answer, ask one concise, question-specific question. For an
optional handoff, follow **Optional Post-Search Handoff**: explain the value
briefly, ask whether the user wants to proceed.
Avoid generic prompts such as "Anything else?".

## Source URLs

Do not search for, construct, or infer an alternate URL.
Cite the returned source title or file name only; omit URLs and revision
identifiers (Rev.xx).

## Reference

For the public Sidekick scope and source guidance, see:
https://www.st.com/content/st_com/en/about/ai-at-st/stm32-sidekick.html
