---
name: cube-agentic-ai-esw-environment-setup
description: Route Python setup and migration dependency issues through the project-scoped STM32Cube Agentic AI installer. Never run pip or bundle Python paths directly.
license: LICENSE.md
---
# eSW environment setup

## Purpose

Python 3.10 or later is required. The installer checks the Python prerequisite
and provisions the migration packages during `setup`. The selected interpreter
is stored in the project's `.cube-ai/esw-python/` directory, keyed by ESW
bundle version. A project can choose its own interpreter; projects selecting
`venv` for the same ESW version share that version's bundle-local environment.
A new ESW version deployed by remove then add starts from the project's
previous choice; with `venv`, its environment is created by the doctor fix in
step 2.

## Procedure

1. For a new project, use the installer setup command and choose the Python for
   that project when needed:

   ```text
   cube agentic-ai setup --project-folder <project> --python auto|venv|<absolute-path>
   ```

   `auto` is the default. It uses the saved choice for this project and ESW
   version; otherwise it detects Python and uses a bundle-local venv when the
   detected interpreter is an active virtual environment or is externally
   managed. A compatible installed package version is not upgraded.

2. If a Python-backed workflow fails later, diagnose the deployed project:

   ```text
   cube agentic-ai doctor <project> --bundles cube-agentic-ai-esw
   ```

   Use `--fix` when the user asks to repair declared dependencies. Python
   packages are resolved into the interpreter selected for this project; the
   Python executable itself is never installed by the connector.

3. If Python 3.10 or later is unavailable, ask the user to install it. If a
   bundle venv is missing or cannot run, do not fall back silently; run
   `doctor <project> --bundles cube-agentic-ai-esw --fix`. The Python of a
   project is chosen when `setup` creates it; `setup` refuses a deployed
   project, so do not run it to change that choice.

## Runtime contract

- Bundle-local Python files may be declared as `resource` artifacts in `services.json`.
- Those files must not appear in `fileFamilies` because they are not project-deployable files.
- The bundle owner contract permits bundle-private runtime assets when they are declared as resources and omitted from deployment.
- The user-facing skills must invoke the stable dedicated Cube commands and
   must not refer to bundle-local script paths.

## Example

```text
Use `setup` for a new project. For an existing project with a Python-backed
workflow issue, run `doctor <project> --bundles cube-agentic-ai-esw`; use
`--fix` only when repair is requested. Never invoke `pip`, `python`, or a
bundle-local script path directly.
```