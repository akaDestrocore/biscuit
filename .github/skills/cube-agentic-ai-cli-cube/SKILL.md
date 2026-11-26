---
name: cube-agentic-ai-cli-cube
description: Explains how to install and use STMicroelectronics STM32CubeCLI (the `cube` command). Use when setting up the CLI; discovering commands; managing (installing, updating, removing) local or project bundles, dependencies, licenses, downloads, and lock files; configuring paths, registries, and environment overrides.
license: See LICENSE.md
---
# STM32CubeCLI

The STM32CubeCLI is an ecosystem of individually installable tools and resources, distributed as **bundles**. The base platform to run and access and manage bundles is the `cube` CLI tool. It discovers and manages bundles, and invokes the commands they provide.
The `cube` tool is itself distributed as a bundle, called `cube-wrapper`, which is used for updating itself.

- Inspect before changing anything. Do not reinstall an existing CLI, change
  registries, install bundles, or remove packages merely to explain their use.
- Use trusted bundle sources. Bundles can contain executable code, not just
  passive resources.
- Preserve license and confirmation prompts. Do not add `--yes`, `--force`, or
  elevated privileges by default, user confirmation and license acceptance is required before installation.

## 1. Check whether the CLI is already installed

On Linux or macOS:

```bash
command -v cube
```

On Windows PowerShell:

```powershell
Get-Command cube
```

If found, no installation should be necessary.

## 2. Install when needed

By default, installation is done per user, no privilege elevation required.

### Linux / macOS, using Bash

Requires Bash, `curl`, and `unzip`, plus network access to the installer and bundle
downloads. Confirm support for the target OS and architecture before proceeding.

```bash
curl -fsSL https://developer.st.com/bundles/install/install.sh | bash -
```

### Windows, using PowerShell

```powershell
irm https://developer.st.com/bundles/install/install.ps1 | iex
```

### Verify installation and PATH

Follow the installer's instructions to refresh the shell environment, or open a
new terminal. If `cube` is still not found, ensure the installer's reported binary
directory is on `PATH`; do not assume a user-specific absolute path. An IDE may
need restarting to inherit the updated environment.

```text
cube --version
cube --help
```

## 3. Understand bundles and dynamic commands

A **bundle** is a package of a tool or resources. It can contain executables,
runtimes, scripts, libraries, templates, documentation, or other assets.

Bundle metadata describes its name, version, supported platform, licensing, and
optionally its dependencies, commands, runtimes, and environment configuration.
A resource-only bundle need not add any commands. Bundle archives use the
`.bundle` extension; bundle metadata is described by a `CubeBundle.json` manifest.

The CLI has two related layers:

1. **Bundle management:** `cube bundle ...` discovers and manages packages.
2. **Bundle-provided capabilities:** `cube <command> ...` invokes a command
   contributed by a bundle loaded by the CLI.

Installing additional bundles dynamically extends the available subcommands.
There is no single fixed command list that every installation shares. A bundle
can provide multiple commands, and a command name need not match its bundle name.
Some exposed names can include a namespace, such as a colon; use the name exactly
as shown by help.

Bundles can declare dependencies on other bundles by name and version
requirement. Those dependencies can themselves depend on more bundles.

## 4. `cube` CLI philosophy

Most subcommands provide a `--help` flag to explain further usage, e.g.

```text
cube --help
cube bundle --help
cube bundle install --help
cube bundle update --help
cube bundle ... --help
cube <dynamic subcommand> --help
```

The `cube` tool provides a fixed set of flags and sub commands, `cube [flags] <subcommand>`, these are listed by `cube --help`. The order is important, the cube flags must be placed before the subcommand.
Subcommands may provide additional flags that may be combined, e.g.
`cube --verbose cmake --version`, which would launch the `cmake` subcommand with the `--version` flag provided to cmake, while `--verbose` is provided to the `cube` tool itself.

Most `cube` commands support a JSON mode, which can be enabled with `--json` flag, e.g.
`cube --json bundle install <bundle-identifier>`, which would return a JSON object with the result.
JSON mode by default does not allow interactive prompts, like license acceptance, for this `--yes` can be supplied to accept a license, however, the user must have approved the license agreement before.

## 5. Manage the bundle lifecycle

| Task                                                    | Command                                          |
| ------------------------------------------------------- | ------------------------------------------------ |
| Inspect installed bundle details                        | cube bundle show <bundle-identifier>             |
| Inspect licenses for locally installed bundle           | cube bundle license <bundle-identifier>          |
| Inspect licenses for remote bundle without installing   | cube bundle license --online <bundle-identifier> |
| Inspect licenses for bundles used in the bundle project | cube bundle license --project                    |
| Update all bundles on the system                        | cube bundle update                               |
| Update a selected bundle                                | cube bundle update <bundle-identifier>           |
| Download without installing                             | cube bundle download <bundle-identifier>         |
| Install a bundle from online registry                   | cube bundle install <bundle-identifier>          |
| Install a local archive                                 | cube bundle install <path-to-archive.bundle>     |
| Remove a selected bundle                                | cube bundle remove <bundle-identifier>           |
| Clean unused bundle versions                            | cube bundle autoremove                           |
| List license of cube-wrapper itself                     | cube --help-license                              |

A `<bundle-identifier>` is on the form of `<bundle-name>[@version-or-range]`, but it never includes platform details.
Here are some example valid bundle-identifiers:

```text
cmake
cmake@1.2.3
cmake@^1.2.0
cmake@~1.2.1
"cmake@>=1.2.0 <2.0.0"
```

## 6. Manage project bundles

The `cube` tool can manage project bundles. Which is a reproducible set of bundle identifiers locked to a folder.
This helps to ensure a consistent desired set of bundles are installed, and used for a project, and can be shared with other developers.
To do this, cube commands support a `--project` flag. By installing a project bundle, it will allow to run the desired version of a command.

Example: Create a bundle project for cmake

```bash
# Create an empty bundle project
mkdir folder && cd folder && cube bundle init --project

# Install a bundle into the project (installs on system if needed)
cube bundle install --project cmake

# Show bundle project contents
cube bundle show --project
```

## 7. Configure paths, registries, and environment overrides

Configuration is done persistently using `cube --set <key> <value>` command and `cube --unset <key>` command.
`cube --get-current-value <key>` can be used to check active value.
Temporary configuration can be done through environment variables, which override persistent settings for the current shell session.
Persistent key values for active environment variables are always written in lower-case, e.g. `cube --set cube_bundle_registry` maps to `CUBE_BUNDLE_REGISTRY` environment variable.

See `cube --help` for more environment variables.
