# v0.0.7 PluginHost: implementation plan / план реализации

Research date / Дата проверки: 2026-12-03. This is a design note, **not an implementation or security-test claim**. Наличие этого документа не означает, что функции уже реализованы.

## Scope and trust boundary / Область и граница доверия

The requested first milestone is feasible without executing arbitrary downloaded code: install a declarative, versioned manifest, run a **shipped** `FluxBarPluginHost.exe`, and render its validated data using a shipped QML card. The demo can report actual local time from `QDateTime`, explicitly titled “Plugin demo / Демонстрация плагина”; its value is real and is not substitute telemetry for another widget.

Для первого выпуска безопаснее поддержать только декларативные пакеты. Манифест не должен содержать исполняемые команды, скрипты, DLL, QML, URL импорта или произвольные пути. Чужой QML выполняет JavaScript и может импортировать расширения: запуск такого QML в главном процессе не подходит для недоверенного плагина. API источников данных и компонент отображения следует разделить.

**A child process is crash separation, not a sandbox.** A normally started QProcess child has the invoking user's rights. A permission list only controls FluxBar's own broker; it cannot stop a native child reading files or opening the network itself. Until a restricted launcher is implemented and tested, reject `kind: executable`, native libraries, and custom QML. Do not silently downgrade an executable plugin to an unrestricted launch. [Qt 6.8 QProcess](https://doc.qt.io/qt-6.8/qprocess.html)

## Concrete components / Компоненты

Suggested files for the implementation owner:

| Component | Responsibility |
| --- | --- |
| `src/plugins/PluginManager.{h,cpp}` | Install, validate, list, enable/disable, uninstall; maintain local install metadata and registry entries |
| `src/plugins/PluginProtocol.{h,cpp}` | Pure JSON schema/value validation and bounded frame decoder, shared with host/tests |
| `src/plugins/PluginSession.{h,cpp}` | Async QProcess lifecycle, message ids/deadlines/backoff, map host errors to one source status |
| `src/plugins/PluginHost.cpp` | Shipped executable; implement only allowlisted declarative providers; no native plugin loading |
| `src/platform/windows/PluginProcessLimits.{h,cpp}` | Optional Windows resource limits; all Windows calls remain outside UI/core plugin logic |
| `plugins/demo-clock/manifest.json` | Manifest-only real local-clock demo; install disabled until selected by user |

One session per enabled plugin **source**, not per visible instance. Widget Engine subscribes all instances to that source. Start on first eligible visible consumer, stop when the last consumer is disabled/hidden; wake only at the negotiated interval. Source error leaves the rest of the application and unrelated hosts usable.

Do not link PluginHost to `fluxbar_core`: that would transitively pull in shell/recovery/system integrations. Link only `Qt6::Core` plus a small protocol library. No Qt GUI/QML, WebEngine, shell helper, or Watchdog capabilities are needed for the demo. Main must never `QLibrary::load` a plugin package.

## Manifest v1 / Манифест v1

Example contract; names are a **proposed FluxBar API**, not an existing external API:

```json
{
  "manifestVersion": 1,
  "apiVersion": 1,
  "id": "org.fluxbar.demo.clock",
  "version": "1.0.0",
  "kind": "declarative",
  "provider": "local-clock",
  "name": {"ru": "Часы плагина", "en": "Plugin clock"},
  "description": {"ru": "Пример внешнего источника", "en": "External source example"},
  "permissions": ["clock.read"],
  "widgets": [{
    "id": "time",
    "icon": "clock",
    "zones": ["left", "right", "island-expanded", "desktop"],
    "sizes": ["compact", "expanded", "custom"],
    "minSize": [72, 36],
    "maxSize": [600, 400]
  }],
  "refreshIntervalMs": 1000
}
```

Validation should reject an unsupported manifest/API major, unrecognized kind/provider/permission, duplicate ids, excessive list counts, malformed localized strings, unsupported zones/sizes, non-finite/out-of-bounds geometry, and refresh below the provider minimum. `icon` must be a shipped icon token, not arbitrary SVG markup or a path. String bounds: ids ≤96, translated names ≤80, descriptions ≤400 characters. Manifest file ≤64 KiB; widgets ≤16; permissions ≤16. Limit numbers before allocating models.

Package installation for this milestone should copy only the normalized manifest into an app-owned per-user plugins directory using `QSaveFile`, into an id-derived directory. Require a local user-chosen JSON file; do not download on behalf of arbitrary manifest URLs. Do not preserve arbitrary sibling files or accept archives, symlinks, junctions, traversal paths, environment expansions, or executable entrypoints. An id matching `[a-z][a-z0-9]*(\.[a-z0-9][a-z0-9-]*)+` can map to a directory without interpreting paths. Revalidate the installed manifest before every enable, not just at installation. [Qt JSON parsing](https://doc.qt.io/qt-6.8/qjsondocument.html)

## JSONL protocol v1 / Протокол

Use the QProcess private stdin/stdout pipes, not a public listening TCP server. Start the fixed bundled absolute executable with a separate argument list and a controlled working directory/environment; do not construct shell commands. Stdout carries protocol only; stderr is drained separately with a capped diagnostic tail and must never be shown as rich text. No raw personal settings, Codex/GitHub credentials, process history, or arbitrary filesystem access are passed to the host.

Suggested exchange:

```json
{"v":1,"id":1,"method":"initialize","params":{"pluginId":"org.fluxbar.demo.clock","provider":"local-clock","grantedPermissions":["clock.read"],"intervalMs":1000}}
{"v":1,"id":1,"result":{"ready":true,"apiVersion":1}}
{"v":1,"method":"sample","params":{"sequence":1,"timestamp":"2026-12-03T12:00:00+03:00","state":"ready","value":"12:00"}}
{"v":1,"id":2,"method":"stop"}
{"v":1,"id":2,"result":{"stopped":true}}
```

Limits for both directions: maximum one line 64 KiB, accumulated undecoded input 128 KiB, JSON nesting checked to 12, 32 fields per object, arrays ≤128 elements, strings ≤4096 chars. Check the cap while appending chunks, including a peer that never sends `\n`; QJsonDocument parsing itself is not a buffer limit. Accept optional `\r` before newline. Reject malformed JSON, non-object roots, wrong types, unknown protocol versions, non-finite numbers, invalid states, stale sequence numbers, or data for another plugin. Consume all frames per read and retain a bounded partial frame. Cap a read-cycle frame count to prevent event-loop starvation.

Requests use monotonically increasing integer ids; only one pending control request is needed. Initialization timeout 3 s, command timeout 2 s. A provider with 1 s refresh becomes stale after a bounded grace period, not instantly on one missed tick. An invalid frame disables the offending session with `protocol-error` and leaves last sample visibly stale or clears it; never show an old value as fresh. A host-reported URL/action is not executed. Future brokered actions need a separately validated allowlist and explicit UI intent.

Use asynchronous `started`, `readyReadStandardOutput`, `readyReadStandardError`, `finished`, and `errorOccurred` handling. No blocking `waitForFinished` in ordinary UI work. At stop, send `stop`, close write channel, and enforce a bounded kill deadline. EOF on stdin makes the host exit, so parent death does not leave a polling host. Unexpected crashes: at most two restarts per minute with exponential backoff; then source unavailable until manual retry/config change. Disabled sources cancel restart timers and must not relaunch. [QProcess channels and lifecycle](https://doc.qt.io/qt-6.8/qprocess.html)

## Optional Windows resource constraints / Ограничения процесса

For a bundled declarative host, resource constraints can be added without claiming that the host executes untrusted native code safely. A Windows Job Object supports memory, active-process, CPU and lifetime policies. Suggested initial bounds: one active process, 128 MiB commit, kill-on-job-close, below-normal priority and bounded CPU. Check every API result and surface “limits unavailable” honestly. Set up restrictions before enabling the provider; a host that begins data work only after a validated initialize message permits setup after creation without doing plugin work in the gap. A genuinely untrusted executable needs a stronger suspended-launch path, not this cooperative handshake. [Job Objects](https://learn.microsoft.com/en-us/windows/win32/procthread/job-objects), [AssignProcessToJobObject](https://learn.microsoft.com/en-us/windows/win32/api/jobapi2/nf-jobapi2-assignprocesstojobobject)

A Job Object does **not** prevent arbitrary file/network reads or replace capability checks. Restricted tokens can remove privileges and restrict securable-object access; AppContainer provides additional resource/capability isolation. Either requires a dedicated tested Windows launcher and carefully scoped broker. Do not request elevation, modify system policies, or claim “full sandbox” from a separate exe/resource limit. Keep executable plugin support disabled until that work exists. [Restricted tokens](https://learn.microsoft.com/en-us/windows/win32/secauthz/restricted-tokens), [AppContainer isolation](https://learn.microsoft.com/en-us/windows/win32/secauthz/appcontainer-isolation)

## Management and tests / Управление и проверки

Studio should show installed/enabled/in-use/unavailable state, declared permissions, API/version compatibility, and a concise reason for rejection. Enabling only starts collection when some instance is eligible. Disable stops the source before removing registry entries; uninstall stops then removes only the owned manifest and that plugin's widget instances, through the normal undoable configuration action. Keep unrelated widgets and user notes/history intact. Do not allow disabling the native shell recovery subsystem through plugins.

Meaningful automated cases:

1. Manifest parse/validation: valid demo, unsupported major, unknown permissions/kinds/providers, duplicate ids, limits, traversal, missing localized labels, malformed geometry and refresh.
2. Frame decoder: fragmented frames, multiple frames, CRLF, missing newline, oversized line, malformed/non-object/deep JSON, wrong field types and stale samples.
3. Session integration: handshake/sample/stop, real child crash, startup/response timeout, output flood, parent-pipe EOF, capped restarts, disabled consumer never respawns, one source for two independent widget instances.
4. Installation: atomic failure preserves prior manifest, invalid import changes nothing, uninstall cannot escape the app plugins directory, enabling cannot execute a manifest-specified command.
5. Main-process health: unrelated timer/widget still updates after host failure; application/Watchdog/taskbar recovery are untouched.
6. Packaged smoke: PluginHost deployed with Qt6Core/MSVC runtime; no developer PATH dependency. Windows resource-limit assertions should be conditional on actually implemented constraints, never just presence of a settings flag.

## Actual inspection / Фактический аудит

At audit time the project has no plugin subsystem or PluginHost target. `ShellIntegration` already provides a separate Qt Core helper with async signals and bounded timeout; `CodexAdapter` already parses bounded JSONL. Reuse the pattern, **not their shell/Codex authority**. Existing recovery helpers must keep their own protocol and lifecycle. `scripts/deploy.ps1` currently copies four fixed helpers and would need the new host added explicitly. No PluginHost execution, OS confinement test, or code change was performed for this note.
