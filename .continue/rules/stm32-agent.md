# STM32 Project Rules (GENX_400HF_L)

- Target MCU: STM32F4 series (see `.vscode/svd/STM32F407.svd`).
- Before proposing hardware register changes, peripheral init sequences, or debugging peripheral bugs, check available MCP tools (`stm32-errata-hunter`, `stm32-sidekick-kb`, `cubeprog`) when relevant.
- Prefer concise, verifiable C code and explicitly state assumptions when datasheet/errata confirmation is needed.