# Native Windows integration — v0.0.6

## 2026-12-02 — replacement startup and remote hide completion

The live settings window reported "Taskbar remained visible; restored". A single
50 ms verdict was ending the lease. Remote guard hides now use ShowWindowAsync;
verification retries only the current reveal episode within 1.5 seconds. Actual
HIDE events confirm progress/reset the deadline during repeated reveal bursts.
SHOW/HIDE/LOCATIONCHANGE hooks remain filtered to captured identities and stop
before restoration. An async event guard cannot promise zero compositor frames.

replaceOnLaunch is an explicit persisted preference, default false. Each process
starts fresh recovery validation, prepares the native tray helper, then arms the
Watchdog before hiding Windows. Safe mode / --independent override the preference.
Cancellation invalidates validation so a late preparation reply cannot re-arm it.
Start11 and Windows autostart are unchanged.

## Historical v0.0.5 baseline

Source audit: RecoveryManager::checkExplorer() combined changed HWND/PID/class
with any visible captured taskbar. A shell request to show the same taskbar
therefore called restore(), stopped replacement, and restored the old autohide
mode itself. AppBar/StartMenuExperienceHost were not the direct cause of that
branch. Windows shell visibility still uses implementation-detail class names.

The replacement lease now installs an EVENT_OBJECT_SHOW out-of-context WinEvent
observer after the Watchdog handshake. Only a previously journalled HWND with
matching PID/class and original visible=true can be hidden again. This path
does not call ABM_SETSTATE or change AppBar position. A changed Explorer identity
still ends replacement and invokes recovery. The observer is removed before
restore and does not intercept keyboard input. Failure to install/rehide restores
Windows. The existing one-second Explorer identity check remains a safety check,
not an aggressive timer hiding the taskbar.

Central Start delegates to documented Ctrl+Esc through SendInput; no custom Start
window is instantiated. The search/index service remains for app/pin operations.
Input injection respects UIPI; held modifiers cause a visible error rather than
modifying their state. No private COM activation, system-file edits, injection
or StartMenuExperienceHost manipulation. Physical Win/Win+X/etc are untouched.

Limit: an out-of-context accessibility event is asynchronous; this cannot promise
zero compositor frames of shell taskbar exposure on every Windows revision.
Class-name taskbar discovery is not a public replacement-shell contract. Physical
keyboard and exact 25H2 release certification require observation on that OS.
This computer reports build 26300; it is not a clean 25H2 certification machine.

## Installed Start override

On this computer Start11 is enabled (Windows Pro style), and Explorer also loads
Windhawk. The user explicitly asked to keep Start11 enabled; neither product's
configuration was changed. Ctrl+Esc from FluxBar opened the configured Start11
menu during an active replacement lease. A simultaneous desktop snapshot recorded
Shell_TrayWnd visible=false, ABS_AUTOHIDE=1, and work area 2880x1822, unchanged
from the active lease. Evidence: build/ascii/v005-native/start11-active-desktop.json.
This verifies the configured menu, not stock Microsoft Start with overrides off.
The StartMenuExperienceHost visibility indicator does not identify Start11 menus.
The user then manually confirmed physical Win, Win+S/X/E/D/A/N/Tab and Alt+Tab
all worked. The post-test snapshot still recorded visible=false/state=1 and the
same work area. Manual restore returned visible=true/state=0. This evidence is
specific to the current Windows/Start11 configuration, not every shell override.

Sources:
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwineventhook
- https://learn.microsoft.com/en-us/windows/win32/winauto/event-constants
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendinput
- https://support.microsoft.com/en-us/windows/keyboard-shortcuts-in-windows-dcc61a57-8ff0-cffe-9796-cb9706c75eec

## v0.0.6 — edge reveal, tray and desktop

The auto-hide path also changes taskbar location. A SHOW-only observer misses
that event class. The lease now subscribes separately to EVENT_OBJECT_LOCATIONCHANGE
and SHOW; both filter exact captured HWND/PID/class and original visibility.
No periodic timer force-hides windows. Event bursts are coalesced in one 16 ms
single shot; ShowWindow applies the visibility change after the event transaction.
Final visibility is verified after a 50 ms quiet period. Fresh reveal events are
not discarded while an older hide is being verified. Both subscriptions and
queued work are removed before restoration.
Asynchronous WinEvent still cannot guarantee zero compositor frames of exposure.

Real crash QA exposed a late auto-hide/work-area change during dead AppBar cleanup.
WindowSystem.restoreCapturedStable checks actual visibility and original
ABM_GETSTATE twice, 150 ms apart, before removing the journal. Failed checks are
retried for at most 8 seconds. Watchdog and emergency/startup restore share the
implementation. Successful leases clear their records, preventing later shutdown
from applying stale settings. Protocol 3 gates this stronger helper capability;
the old JSON array journal remains readable. No SPI_SETWORKAREA workaround is used.

The hidden-icons bridge uses public UI Automation InvokePattern on Explorer's
actual overflow button. Independent mode uses a one-shot FluxBarShellHelper;
replacement caches the pattern before hiding the taskbar, because the hidden
taskbar's UIA tree is empty here. The worker blocks on stdin without polling,
exits on disable/restore/parent EOF and has 4-second startup/command deadlines.
Popup success checks visibility and DWM cloaking. Windows owns its position;
the popup is not anchored to the FluxBar arrow, as confirmed by the user.
The button selector is limited to the overflow ID/class or RU/EN hidden-icons label;
SystemTrayIcon alone is deliberately insufficient (network/volume share that ID).
UIA is supported; Explorer's selectors and overflow HWND class are implementation
observations, not a public shell-replacement contract. No remote memory access,
custom icon impersonation, code injection or registry mutation is used.
The original popup keeps real clicks, context menus and tooltips. A custom FluxBar
grid, pinned icons and size/theme controls are not exposed as working features.
Missing/changed selectors fail visibly without showing the entire taskbar.

An auto-hide flag change alone is not an Explorer identity change. The lease
compares HWND/PID/class and does not periodically fight shell state flags.
The original flags remain in the recovery journal. Native state-mode QA keeps
the lease active after changing flags and Show Desktop. AppBar accounts for the
existing native reservation floor: panel top equals work bottom even with a
44-DIP configured content height and zero margin. No SPI_SETWORKAREA is used.

Show Desktop delegates to documented SendInput Windows+D. It does not
loop over user windows to minimize them. Start remains Ctrl+Esc; the user's
explicit choice to keep Start11 enabled is preserved.

Sources:
- [Windows shortcuts](https://support.microsoft.com/en-us/windows/keyboard-shortcuts-in-windows-dcc61a57-8ff0-cffe-9796-cb9706c75eec)
- [ToggleDesktop investigated](https://learn.microsoft.com/en-us/windows/win32/shell/ishelldispatch4-toggledesktop)
- [UI Automation patterns](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationelement-getcurrentpattern)
- [Event constants](https://learn.microsoft.com/en-us/windows/win32/winauto/event-constants)

Native QA found that the Shell.Application ToggleDesktop COM method returned
success without switching the desktop on this installation. The product now
uses the documented Windows+D shortcut via SendInput with held-modifier checks
and partial-send key-up cleanup. It preserves Windows' own restore behavior,
respects UIPI, and installs no keyboard hooks. No manual window-minimize loop.
The native move/reveal recovery probe also exposed an immediate callback race:
SHOW hid successfully, but a second move caused guard failure and safe restore.
Hides are now coalesced in one event-triggered 16 ms single-shot dispatch, after
the show/move transaction. This is not a periodic hide loop; queued work is
cancelled before restore. An asynchronous one-frame exposure remains possible.
