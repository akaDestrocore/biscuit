# `stlinkgdbtarget` debug configuration reference

> **Generated on:** 2026-09-14
> **Last updated on:** 2026-09-14
> **Debug type:** `stlinkgdbtarget` — "STM32Cube: STM32 Launch STLink GDB Server"
> **Requests:** `launch` ("STM32Cube: Launch ST-Link GDB Server"), `attach`

This document describes every attribute of a `stlinkgdbtarget` debug configuration: whether it is mandatory, its default value, and how to obtain the value.

---

## 1. How to read this document

Two different notions of "mandatory" apply:

| Level                | Meaning                                                                                                               |
| -------------------- | --------------------------------------------------------------------------------------------------------------------- |
| **Schema-required**  | Required by the configuration schema. VS Code reports a problem in `launch.json` when the attribute is missing.       |
| **Runtime-required** | Checked when the debug session starts. The session fails with an explicit error message when the check does not pass. |

> For `stlinkgdbtarget`, **no attribute is schema-required**: neither `launch` nor `attach` declares a required attribute. All the mandatory constraints listed below are runtime constraints.

### Values resolved automatically when the session starts

Before any validation, the debug session completes the configuration:

1. A snapshot of the configuration received from the client is kept, together with the process id of the client instance, for diagnostic purposes.
2. Values selected through a pick list are unwrapped and the configuration is flagged as "configured".
3. When `cwd` is set, the first CMake project found under that directory becomes the active project of the session.
4. `deviceName`, `deviceCore` and `deviceTrustzone` are filled from the STM32Cube project setup — **only when they are not already provided**. When the project setup carries no TrustZone information, TrustZone is considered disabled. The device description is then resolved from `deviceName` in the installed CMSIS packs.
5. When `svdPath` is empty and both the device and `deviceCore` are known, the SVD file is resolved automatically.
6. When `serverApID` is not provided, it is computed from the debug description of the device: the debug entries are filtered by the processor name of the project setup or, failing that, by the processor name deduced from `deviceCore`; the access port of the first matching entry is used, and `0` is used as last-resort fallback.
7. When `quickReset` is not provided, it is set to `["monitor reset", "tbreak <runEntry>", "continue"]`, where `<runEntry>` is the `runEntry` value, or `main` when `runEntry` is not set.

The project setup is located from the last image (or symbol) file declared in `imagesAndSymbols`; when it cannot be found that way, the settings of the active project are used.

### Checks performed when the session starts

Applicable to `launch` and `attach`:

- `deviceName` must be set **and** known in the installed CMSIS packs — otherwise: _"Device not found: run "Setup STM32Cube project(s)" command or set "deviceName" attribute"_.
- `deviceCore` must be set — otherwise: _"Core not found: run "Setup STM32Cube project(s)" command or verify "deviceCore" attribute"_.

> **MANDATORY — when `deviceName` or `deviceCore` is not set** in the debug configuration, you **MUST**:
>
> 1. Run the **"Setup STM32Cube project(s)"** command first (do not guess or invent the values, and do not launch the debug session before this step).
> 2. Read the result in the project's `.settings\ide.store.json` file (searched from the binary's folder upwards), and use it to fill the configuration:
>    - `device` → `deviceName` (e.g. `STM32H747XIHx`)
>    - `core` → `deviceCore` (e.g. `Cortex-M7`)
>    - `tz` → `deviceTrustzone` (when present)
>    - `pname` → processor name, used to compute `serverApID`
>
> Only if `.settings\ide.store.json` is still missing or does not contain `device` / `core` after running the command, ask the user for the values.

- `program`, when set, must exist on the filesystem.
- `gdb`, when set, must exist on the filesystem.
- `serverPort` must not be an empty string (`""`); an absent attribute is accepted.
- When `serverExe` is set, `serverCwd` must be set too — otherwise: _""serverExe" is set, please provide the ST-Link gdb server path via "serverCwd"."_
- `serverInterfaceFrequency`, when set and different from `Auto`, must be a positive integer within the 32-bit range — otherwise: _"Server Interface Frequency: incorrect value, please use the suggested values in the debug configuration."_
- Every `loader` path declared in `serverExtLoader` must exist — otherwise: _"External loader file(s): … not found in the filesystem."_; at most **one** entry may set `initialize` to `true` — otherwise: _"External Loader: only one external loader can be initialized."_
- When `serverSemihosting.enabled` is true, `mode` must be `console` or `all` — otherwise: _"Semihosting mode: incorrect value, please use the suggested values in the debug configuration."_
- Power Pulse mode is checked on the target, unless `serverForcePCM` is `true` or no image file is declared. When Power Pulse mode is detected, the session is rejected with a message warning that the flash content is guaranteed only for 5 programming cycles, and recommending either to add `serverForcePCM` to the configuration or to disable the PM option bit on the target.

Applicable to `attach` only:

- `serverHost` **and** `serverPort` must both be provided — otherwise: _"For attach request, please provide "serverHost" and "serverPort" attributes in the debug configuration."_ (a dedicated message is issued when only one of the two is missing).

Applicable to `launch` only:

- Every non-empty `symbolFileName` and `imageFileName` of `imagesAndSymbols` must exist on the filesystem. When no image file is declared, a warning only is logged (_"No image file loaded, see imagesAndSymbols attribute in the debug configuration."_).

### Session behavior worth knowing

- The ST-Link GDB server is started only for a `launch` request and only once the device is known.
- A reset strategy is applied right after the connection to the target; it is driven by `serverReset`.
- The Live Watch GDB client is started **unless** `liveWatch.enabled` is explicitly `false`, so Live Watch is active when the attribute is absent.

### Command variables usable as values

| Command                                                                               | Returns                                                           |
| ------------------------------------------------------------------------------------- | ----------------------------------------------------------------- |
| `${command:st-stm32-ide-debug-launch.build}`                                          | Runs the default build of the project before the debug session.   |
| `${command:st-stm32-ide-debug-launch.get-projects-binary-from-context1}` … `context5` | Path of the built binary of the 1st … 5th project of the context. |
| `${workspaceFolder}`                                                                  | Standard VS Code variable: root folder of the workspace.          |

---

## 2. `launch` request attributes ("STM32Cube: Launch ST-Link GDB Server")

### 2.1 General

| Attribute     | Type                            | Mandatory                            | Default                                      | How to get the value                                                                                                                                                |
| ------------- | ------------------------------- | ------------------------------------ | -------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `type`        | string                          | **Yes**                              | —                                            | Fixed value `stlinkgdbtarget`.                                                                                                                                      |
| `request`     | string                          | **Yes**                              | —                                            | Fixed value `launch`.                                                                                                                                               |
| `name`        | string                          | **Yes**                              | —                                            | Free label, e.g. `STM32Cube: Launch ST-Link GDB Server`.                                                                                                            |
| `origin`      | string                          | No                                   | _(none)_                                     | Origin of the debug configuration, e.g. `snippet` when it comes from a proposed configuration.                                                                      |
| `cwd`         | string                          | No                                   | _(none)_                                     | Working directory used to launch GDB. Use `${workspaceFolder}`. Also used to locate the active CMake project.                                                       |
| `preBuild`    | string                          | No                                   | `${command:st-stm32-ide-debug-launch.build}` | When set (non-empty), the project is built before the debug session starts.                                                                                         |
| `program`     | string                          | No (but must exist on disk when set) | `""`                                         | Path of the program to launch. Use `${command:st-stm32-ide-debug-launch.get-projects-binary-from-context1}` or an explicit path.                                    |
| `environment` | object (`string`/`null` values) | No                                   | `{}`                                         | Environment variables for the GDB process, as key/value pairs; a `null` value removes a variable. Example: `{ "PATH": "/new/item:${env:PATH}", "REMOVEME": null }`. |

### 2.2 Device

| Attribute         | Type        | Mandatory          | Default                                                                       | How to get the value                                                                                                                                                                                                   |
| ----------------- | ----------- | ------------------ | ----------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `deviceName`      | string      | **Yes at runtime** | `""` — filled from the project setup when absent                              | Device name (e.g. `STM32H747XIHx`). If not set, **run the _Setup STM32Cube project(s)_ command and use the `device` value of `.settings\ide.store.json`**. Must be known in the installed CMSIS packs.                 |
| `deviceCore`      | string      | **Yes at runtime** | `""` — filled from the project setup when absent                              | Core name (e.g. `Cortex-M7`). If not set, **run the _Setup STM32Cube project(s)_ command and use the `core` value of `.settings\ide.store.json`**; also used to deduce the processor name when computing `serverApID`. |
| `deviceTrustzone` | string enum | No                 | _(none; falls back to the project setup value, otherwise TrustZone disabled)_ | One of `Secure`, `Non-secure`, `Secure-only`, `TZ-disabled`. Leave unspecified when not applicable.                                                                                                                    |
| `svdPath`         | string      | No                 | `""` — resolved automatically when empty and device + core are known          | Path to the SVD file used by the peripheral registers view. Set it explicitly only to override the automatic resolution.                                                                                               |

### 2.3 GDB client

| Attribute        | Type     | Mandatory                            | Default                                                                                                   | How to get the value                                                                                                                   |
| ---------------- | -------- | ------------------------------------ | --------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| `gdb`            | string   | No (but must exist on disk when set) | `""`                                                                                                      | Path to GDB. Leave empty to use the GDB resolved by the IDE, or provide the full path of the GDB of your toolchain.                    |
| `gdbAsync`       | boolean  | No                                   | `true`                                                                                                    | Use `mi-async` mode to communicate with GDB. Always true when `gdbNonStop` is true.                                                    |
| `gdbNonStop`     | boolean  | No                                   | `false`                                                                                                   | Use non-stop mode to control multiple threads independently.                                                                           |
| `openGdbConsole` | boolean  | No                                   | _(none)_                                                                                                  | UNIX only: open a GDB console in the IDE while debugging.                                                                              |
| `verbose`        | boolean  | No                                   | `false`                                                                                                   | Produce verbose log output.                                                                                                            |
| `logFile`        | string   | No                                   | `${workspaceFolder}/gdbClient_log.txt`                                                                    | Absolute path of the file used to log the interaction with GDB.                                                                        |
| `runEntry`       | string   | No                                   | `main`                                                                                                    | If set, run until the start of the specified function. Also used to build the default `quickReset` command list (`tbreak <runEntry>`). |
| `initCommands`   | string[] | No                                   | `[]`                                                                                                      | GDB commands sent after attaching to the target and **before** loading the image.                                                      |
| `preRunCommands` | string[] | No                                   | `[]`                                                                                                      | GDB commands sent after loading the image and **before** resuming the target.                                                          |
| `quickReset`     | string[] | No                                   | `["monitor reset", "tbreak main", "continue"]` — regenerated from `runEntry` when the attribute is absent | GDB commands sent to the target when the reset button of the debug toolbar is used. Override to customize the reset behavior.          |

### 2.4 Images and symbols

`imagesAndSymbols` — array of objects. Default:

```json
[
  {
    "imageFileName": "${command:st-stm32-ide-debug-launch.get-projects-binary-from-context1}",
    "imageOffset": "",
    "symbolFileName": "${command:st-stm32-ide-debug-launch.get-projects-binary-from-context1}",
    "symbolOffset": ""
  }
]
```

| Sub-attribute    | Type   | Mandatory                                          | Default                                                                  | How to get the value                                                                                                                                                                                                          |
| ---------------- | ------ | -------------------------------------------------- | ------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `imageFileName`  | string | No (a warning is logged when no image is declared) | `${command:st-stm32-ide-debug-launch.get-projects-binary-from-context1}` | Image file to load. Proposed values: `...get-projects-binary-from-context1` to `...context5`, or any explicit path. Must exist on disk when non-empty (`launch` only). Its presence also triggers the Power Pulse mode check. |
| `imageOffset`    | string | No                                                 | `""`                                                                     | Offset at which the image is loaded. Leave empty to load at the address contained in the file.                                                                                                                                |
| `symbolFileName` | string | No                                                 | `${command:st-stm32-ide-debug-launch.get-projects-binary-from-context1}` | Symbol file to load. Same proposed values as `imageFileName`. Must exist on disk when non-empty (`launch` only).                                                                                                              |
| `symbolOffset`   | string | No                                                 | `""`                                                                     | Offset at which the symbols are loaded.                                                                                                                                                                                       |

> The **last** entry holding an `imageFileName` (or, failing that, a `symbolFileName`) is used to locate the STM32Cube project setup, and therefore to fill `deviceName`, `deviceCore` and `deviceTrustzone` automatically.

### 2.5 ST-Link GDB server

| Attribute                   | Type                            | Mandatory                                 | Default                                                                               | How to get the value                                                                                                                                                                                                                                                                                                                       |
| --------------------------- | ------------------------------- | ----------------------------------------- | ------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `serverExe`                 | string                          | No, but **requires `serverCwd` when set** | `ST-LINK_gdbserver`                                                                   | Executable of the target server to launch (Cube or the `ST-LINK_gdbserver` path). Leave the default to use the server resolved by the IDE.                                                                                                                                                                                                 |
| `serverCwd`                 | string                          | **Yes when `serverExe` is set**           | `""`                                                                                  | Directory containing the ST-Link GDB server (otherwise the working directory of GDB).                                                                                                                                                                                                                                                      |
| `serverCubeProgPath`        | string                          | No                                        | `""`                                                                                  | Path to the STM32CubeProgrammer (STM32CubeProg) installation. Used/required only when `serverExe` is a path to the ST-Link GDB server.                                                                                                                                                                                                     |
| `serverHost`                | string                          | No                                        | `localhost`                                                                           | Host the GDB client connects to.                                                                                                                                                                                                                                                                                                           |
| `serverPort`                | string                          | No, but **must not be an empty string**   | `61234`                                                                               | Port the ST-Link GDB server listens on. Never set it to `""`, otherwise the launch fails with _"serverPort attribute cannot be empty."_.                                                                                                                                                                                                   |
| `serverEnvironment`         | object (`string`/`null` values) | No                                        | `{}`                                                                                  | Environment variables used to launch the server (otherwise the environment used for GDB); a `null` value removes a variable.                                                                                                                                                                                                               |
| `serverSerialNumber`        | string                          | No                                        | `""`                                                                                  | Serial number of the ST-Link probe. Leave empty when a single probe is connected; otherwise read the serial number from the probe or from STM32CubeProgrammer.                                                                                                                                                                             |
| `serverInterface`           | string enum                     | No                                        | `SWD`                                                                                 | Debug interface: Serial Wire Debug (`SWD`) or `JTAG`, according to the board wiring.                                                                                                                                                                                                                                                       |
| `serverInterfaceFrequency`  | string enum                     | No, but **value-checked when set**        | `Auto`                                                                                | Interface frequency in kHz. Suggested values: `Auto`, `140`, `1000`, `8000`, `21000`, `24000`. Any other value must be a positive integer within the 32-bit range.                                                                                                                                                                         |
| `serverApID`                | string                          | No                                        | `""` in the schema — computed from the debug description of the device (fallback `0`) | AP (Access Port) ID to debug. Set it explicitly only for a multi-AP device when the automatic resolution is not suitable.                                                                                                                                                                                                                  |
| `serverReset`               | string enum                     | No                                        | `Connect under reset`                                                                 | Reset strategy applied after connecting: `Connect under reset` (initialize the device while held in reset), `Software system reset` (core and peripherals reset by a register write), `Hardware reset` (reset pin pulsed), `Core reset` (core only; not available on Cortex-M0, Cortex-M0+ and Cortex-M33), `None` (attach without reset). |
| `serverPendingHaltTimeout`  | string                          | No                                        | `2`                                                                                   | Maximum time, in seconds, the ST-Link GDB server waits for the core to halt.                                                                                                                                                                                                                                                               |
| `serverVerify`              | boolean                         | No                                        | `false`                                                                               | Enable verification of the Flash download.                                                                                                                                                                                                                                                                                                 |
| `serverIncrementalFlashing` | boolean                         | No                                        | `false`                                                                               | Enable incremental flashing (the partition content is checked before flashing).                                                                                                                                                                                                                                                            |
| `serverShared`              | boolean                         | No                                        | `false`                                                                               | Use the ST-Link server (shared mode), useful for multi-core targets.                                                                                                                                                                                                                                                                       |
| `serverHaltAllCores`        | boolean                         | No                                        | `false`                                                                               | Halt all cores.                                                                                                                                                                                                                                                                                                                            |
| `serverForcePCM`            | boolean                         | No                                        | `false`                                                                               | Force programming mode even if Power Pulse mode is enabled. Set it to `true` to skip the Power Pulse check.                                                                                                                                                                                                                                |
| `serverLogFile`             | string                          | No                                        | `${workspaceFolder}/stlinkgdbserver_log.txt`                                          | Path of the ST-Link GDB server log file.                                                                                                                                                                                                                                                                                                   |
| `serverPortRegExp`          | string                          | No                                        | `""`                                                                                  | Regular expression used to extract the port from the server output (for example a line such as `Listening on port 41551`). Ignored when the port is already set.                                                                                                                                                                           |
| `serverStartupDelay`        | number                          | No                                        | `0`                                                                                   | Delay in milliseconds after the server start before continuing the launch. When `serverPortRegExp` is used, the delay starts after the expression matched.                                                                                                                                                                                 |
| `automaticallyKillServer`   | boolean                         | No                                        | _(none; server behavior is `true`)_                                                   | Terminate the launched server automatically when the client disconnects.                                                                                                                                                                                                                                                                   |

### 2.6 External loaders — `serverExtLoader`

Array of objects. Default: `[{ "loader": "", "initialize": false }]`

| Sub-attribute | Type    | Mandatory                                | Default | How to get the value                                                                                                                                      |
| ------------- | ------- | ---------------------------------------- | ------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `loader`      | string  | No, but the file **must exist** when set | `""`    | Path to the external loader (`.stldr`) matching the external memory of the board, typically taken from the STM32CubeProgrammer external loader directory. |
| `initialize`  | boolean | No                                       | `false` | Initialize the external memory for debug support. **Only one** entry of the array may set it to `true`.                                                   |

### 2.7 Semihosting — `serverSemihosting`

Default: `{ "enabled": true, "mode": "console", "port": "61260" }`

| Sub-attribute | Type        | Mandatory                                             | Default   | How to get the value                                                    |
| ------------- | ----------- | ----------------------------------------------------- | --------- | ----------------------------------------------------------------------- |
| `enabled`     | boolean     | No                                                    | `true`    | Enable semihosting.                                                     |
| `mode`        | string enum | No, but **value-checked when semihosting is enabled** | `console` | I/O mode: `console` (console I/O only) or `all` (console and file I/O). |
| `port`        | string      | No                                                    | `61260`   | TCP port used to forward the semihosting console.                       |

### 2.8 RTOS proxy — `serverRtos`

Default: `{ "enabled": true, "port": "60000", "driver": "freertos" }`

| Sub-attribute | Type        | Mandatory | Default                              | How to get the value                                                                                                                                                                                                                                                                       |
| ------------- | ----------- | --------- | ------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `enabled`     | boolean     | No        | `true`                               | Enable the RTOS proxy.                                                                                                                                                                                                                                                                     |
| `port`        | string      | No        | `60000`                              | Port number of the RTOS proxy.                                                                                                                                                                                                                                                             |
| `driver`      | string enum | No        | `freertos` (from the object default) | `freertos` or `threadx`, depending on the RTOS used by the application.                                                                                                                                                                                                                    |
| `driverPort`  | string enum | No        | _(none; set automatically)_          | Port of the selected driver. With `freertos`: `ARM_CM0`, `ARM_CM3`, `ARM_CM3_MPU`, `ARM_CM4F`, `ARM_CM4_MPU`, `ARM_CM7`, `ARM_CM33`, `ARM_CM33_NTZ`, `ARM_CM55`, `ARM_CM85`. With `threadx`: `cortex_m0`, `cortex_m3`, `cortex_m4`, `cortex_m7`, `cortex_m33`, `cortex_m55`, `cortex_m85`. |
| `proxyPath`   | string      | No        | _(none; set automatically)_          | Path to the RTOS proxy binary. Set it only to override the proxy resolved by the IDE.                                                                                                                                                                                                      |

### 2.9 Fault / device register configuration

| Attribute               | Type    | Mandatory | Default | How to get the value                                      |
| ----------------------- | ------- | --------- | ------- | --------------------------------------------------------- |
| `faultDivByZero`        | boolean | No        | `true`  | Raise an exception on divide by zero.                     |
| `faultUnalignedAccess`  | boolean | No        | `false` | Raise an exception on unaligned access.                   |
| `faultHaltOnException`  | boolean | No        | `true`  | Halt the debug session on exception.                      |
| `deviceDebugInLowPower` | boolean | No        | `true`  | Enable debug in low-power mode.                           |
| `deviceStopWDGOnHalt`   | boolean | No        | `true`  | Suspend the watchdog counters while the target is halted. |

### 2.10 Live Watch — `liveWatch`

Default: `{ "enabled": true, "samplesPerSecond": "4" }`

| Sub-attribute      | Type    | Mandatory | Default                                                      | How to get the value          |
| ------------------ | ------- | --------- | ------------------------------------------------------------ | ----------------------------- |
| `enabled`          | boolean | No        | `true` (Live Watch starts unless this is explicitly `false`) | Enable Live Watch.            |
| `samplesPerSecond` | string  | No        | `4`                                                          | Number of samples per second. |

---

## 3. `attach` request attributes

The `attach` request reuses the same attributes with the following differences.

**Attributes available in `attach`:** `origin`, `gdb`, `deviceName`, `deviceCore`, `deviceTrustzone`, `cwd`, `svdPath`, `environment`, `preBuild`, `program`, `gdbAsync`, `gdbNonStop`, `verbose`, `logFile`, `openGdbConsole`, `runEntry`, `initCommands`, `preRunCommands`, `faultDivByZero`, `faultUnalignedAccess`, `faultHaltOnException`, `deviceDebugInLowPower`, `deviceStopWDGOnHalt`, `liveWatch`, `quickReset`, `imagesAndSymbols`, `serverHost`, `serverPort`, `serverForcePCM`, `serverRtos` — all with the same types and defaults as in `launch`.

**Attributes not available in `attach`:** `serverExe`, `serverCwd`, `serverCubeProgPath`, `serverEnvironment`, `serverSerialNumber`, `serverInterface`, `serverInterfaceFrequency`, `serverApID`, `serverReset`, `serverPendingHaltTimeout`, `serverVerify`, `serverIncrementalFlashing`, `serverShared`, `serverHaltAllCores`, `serverExtLoader`, `serverSemihosting`, `serverLogFile`, `serverPortRegExp`, `serverStartupDelay`, `automaticallyKillServer`.

Behavior differences:

| Point                  | Behavior in `attach`                                                                                          |
| ---------------------- | ------------------------------------------------------------------------------------------------------------- |
| Mandatory attributes   | `serverHost` **and** `serverPort` are explicitly required, in addition to `deviceName` and `deviceCore`.      |
| GDB server             | Not started; `serverHost` and `serverPort` must point to the already running ST-Link GDB server.              |
| Image and symbol files | Not checked on the filesystem.                                                                                |
| Power Pulse check      | Skipped when no image file is declared (typical hot-attach configuration) or when `serverForcePCM` is `true`. |

---

## 4. Ready-to-use configuration

### 4.1 `launch`

```json
{
  "type": "stlinkgdbtarget",
  "request": "launch",
  "name": "STM32Cube: Launch ST-Link GDB Server",
  "origin": "snippet",
  "cwd": "${workspaceFolder}",
  "preBuild": "${command:st-stm32-ide-debug-launch.build}",
  "runEntry": "main",
  "imagesAndSymbols": [
    {
      "imageFileName": "${command:st-stm32-ide-debug-launch.get-projects-binary-from-context1}"
    }
  ]
}
```

> This minimal configuration is sufficient when the project has been set up with the _Setup STM32Cube project(s)_ command: `deviceName`, `deviceCore`, `deviceTrustzone` and `svdPath` are resolved automatically, `serverApID` is computed from the device description, and `quickReset` is generated from `runEntry`. Add `serverSerialNumber` when several probes are connected, `serverInterface` / `serverInterfaceFrequency` when the defaults (`SWD`, `Auto`) do not match the board, `serverExtLoader` for external memories, and `serverForcePCM` if the Power Pulse check blocks the launch.

---

## 5. Reserved attributes (set automatically, not to be written in `launch.json`)

| Attribute         | Value                                                           |
| ----------------- | --------------------------------------------------------------- |
| `__pid`           | Process id of the client instance.                              |
| `__isConfigured`  | `true` when at least one value came from a pick-list selection. |
| `__initialConfig` | Copy of the configuration received from the client.             |

---

## 6. Notes

- `serverStartupDelay` is declared as a number but its declared default is the string `"0"`.
- The values of `serverReset` are localized labels (`Connect under reset`, `Software system reset`, `Hardware reset`, `Core reset`, `None`); the default is `Connect under reset`.
- `serverInterfaceFrequency` is validated as a numeric value (or `Auto`), so a frequency outside the suggested list is accepted as long as it is a positive integer within the 32-bit range.
