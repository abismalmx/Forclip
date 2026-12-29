# Forclip — User Guide

[Español](USER_GUIDE.es.md) · [Developer guide](DEVELOPER_GUIDE.md) · [Security policy](SECURITY.md)

This guide explains what Forclip keeps, how to use its controls, and what the privacy features can and cannot do. Forclip 1.1.0 is a GNOME clipboard history for text and images. The maintained application is native GTK 4/libadwaita; a GNOME Shell extension adds background clipboard integration and one-time text completion.

## Contents

1. [What Forclip does](#1-what-forclip-does)
2. [Before you install](#2-before-you-install)
3. [Install and start](#3-install-and-start)
4. [Your first session](#4-your-first-session)
5. [Main window and tray](#5-main-window-and-tray)
6. [Settings explained](#6-settings-explained)
7. [One-time text completion](#7-one-time-text-completion)
8. [Privacy model and limits](#8-privacy-model-and-limits)
9. [Troubleshooting](#9-troubleshooting)
10. [Frequently asked questions](#10-frequently-asked-questions)

## 1. What Forclip does

Forclip keeps a temporary, ordered list of clipboard text and images so you can restore something you copied earlier. You can search the list, set how long entries remain, limit the number of entries, and temporarily pause history with Privacy mode.

With the GNOME Shell extension active, Forclip can notice clipboard changes while its window is closed, show recent entries in the tray, clear or restore clipboard data in the background, and provide shortcuts for one-use text completion. The extension is part of the RPM package but can be enabled separately in GNOME Extensions.

Forclip is not a password manager and does not decide whether text looks secret. It recognizes a password-manager MIME hint only when the application that owns the clipboard publishes it.

## 2. Before you install

### Requirements

- Fedora with GNOME Shell 51 or later.
- GTK 4, libadwaita, GdkPixbuf, GLib, AT-SPI, glycin loaders, and bubblewrap. The RPM declares runtime package requirements.
- GNOME's AppIndicator/KStatusNotifierItem support extension for the tray icon.
- Podman to build an RPM from source. The supplied build script uses a Fedora 45 container.

### Understand the two operating modes

| Mode | What works | What changes |
| --- | --- | --- |
| Native app and extension active | Live background capture, tray menu, background restore/clear, and one-time completion shortcuts. | The Shell extension participates in clipboard handling over the session bus. |
| Native app without the extension | Capture while the window is active, **Capture now**, history, restore while the app can access the clipboard, and settings. | On Wayland, a background native app does not receive every clipboard-change notification. Tray and Shell shortcuts are unavailable. |

## 3. Install and start

The publication folder includes the unsigned Fedora 45 RPM under `dist/`. Verify and install it:

```bash
cd dist
sha256sum -c SHA256SUMS
sudo dnf install ./forclip-1.1.0-1.fc45.x86_64.rpm
```

To build the RPM yourself from the project root:

```bash
./native/scripts/build-rpm.sh
```

Then open **Forclip** from the applications menu. If background capture or the tray is missing, enable **Forclip — Clipboard Privacy** and **AppIndicator and KStatusNotifierItem Support** in GNOME Extensions. Sign out and back in after installing/updating a Shell extension if GNOME still has the old code loaded.

For manual build prerequisites and RPM details, see [`native/README.md`](native/README.md). The build script downloads packages inside Podman; it does not create a signed RPM. Do not treat a checksum as proof of publisher identity when the checksum and package come from the same untrusted source.

## 4. Your first session

1. Open Forclip from the applications menu.
2. Copy a short, non-sensitive text sample in another application. With the extension active, it should appear in the history while Forclip is in the tray. Without the extension, bring the window forward or press **Capture now**.
3. Select **Restore** on an entry to put it back on the system clipboard, then paste in a suitable application.
4. Open **Settings** to choose retention and a maximum entry count that fit your session.
5. Try Privacy mode with synthetic text if you want to see its timing. It clears existing history and stops new history capture until you turn it off.

History is session data. Quitting Forclip clears its owned buffers; entries do not come back after a new launch.

## 5. Main window and tray

### Main window

- **Capture now** reads the clipboard at the time you press it. It is disabled while Privacy mode is on.
- Entries appear newest first with a text preview or image thumbnail, type, size, and age.
- **Restore** sets the entry as the current clipboard content. Other applications can read it while it is available.
- **Remove** drops one history entry and clears the buffer Forclip owns for it.
- **Clear history** removes all history and asks the clipboard owner to replace the current content with empty content.
- The privacy control clears current history and pauses capture. The status area shows when privacy is active.
- Closing the window hides it when the tray integration is active. Use **Quit** from the tray to stop Forclip.

### Tray menu

The tray menu shows Privacy mode, up to eight recent entries, **Clear history**, **Settings**, and **Quit**. Image previews in the menu are thumbnails. Tray/menu D-Bus methods accept the current GNOME Shell host; other session-bus processes are denied by the implementation.

## 6. Settings explained

| Setting | Range / default | What it controls |
| --- | --- | --- |
| History retention | 1–1440 minutes or 1–86400 seconds; 5 minutes by default | When an entry expires. Changing the value prunes entries that are already too old. |
| Maximum entries | 1–500; 50 by default | Count limit. A separate 64 MiB logical history cap also applies. |
| Privacy mode | Off by default | Clears history, pauses capture, and clears the current clipboard copy when its privacy timeout expires. |
| Privacy timeout | 1–60 seconds; 5 seconds by default | How long each clipboard copy may remain while privacy mode is active. Changing it recalculates the current copy's expiry from its original copy time. |
| Clear on lock or session end | On by default | Clears history/clipboard when the app receives the supported GNOME session lock or end-session signal. |
| Open Forclip at login | Off unless enabled | Creates/removes a per-user XDG autostart entry. |
| Completion timeout | 1–60 seconds; 5 seconds by default | Lifetime of the one-use text completion buffer, independently of Privacy mode. |

Forclip saves these settings per user in `~/.config/forclip/settings.ini` (mode 0600) and restores them when the app restarts or the computer boots. Clipboard history content is never written to disk; only preferences are persisted.

## 7. One-time text completion

With Forclip running and its GNOME Shell extension active:

1. Focus a text field and select text.
2. Press **Ctrl+Alt+C**. The extension asks Forclip to read the accessible selection into one locked, one-use buffer.
3. Focus another editable field and press **Ctrl+Alt+V** to insert it.

The buffer is limited to 64 KiB and expires after the completion timeout. A new copy replaces the previous buffer. It is also discarded when used, when it expires, on screen lock/session end, or when Forclip quits. The feature can remain active in Privacy mode; it uses its own timer. If there is no eligible focused app (for example, GNOME Overview), the shortcut reports the problem and preserves the pending copy until expiry.

Selection reading and insertion depend on applications exposing selection and editable text through AT-SPI. Some applications do not expose these controls or may place selected text on the primary selection. Shortcuts can conflict with other GNOME bindings.

## 8. Privacy model and limits

Forclip keeps its own history and completion content in anonymous mapped buffers and attempts to lock those buffers in RAM. It requests core-dump restrictions and wipes its own buffers before releasing them. It bounds text to 1 MiB, images to 4 MiB, image dimensions to 32,768 pixels per side and 16 megapixels total, and logical history to 64 MiB. The kernel's locked-memory quota can be lower; if a buffer cannot be locked, capture can be refused or old entries removed.

These controls protect buffers Forclip owns. They do not guarantee forensic erasure of GTK copies, compositor state, application memory, system clipboard caches, swap outside locked buffers, or data copied by the source/destination application. While an item is restored, the system clipboard must be readable by applications for paste to work. The sender must publish `x-kde-passwordManagerHint` for that protection to apply.

The focused audit and current scan scope are documented in [`SECURITY.md`](SECURITY.md). No project network/telemetry code was found in the reviewed source; system libraries and GNOME components remain part of the runtime trust boundary.

## 9. Troubleshooting

### No live history while the window is closed

Enable **Forclip — Clipboard Privacy** in GNOME Extensions and restart the GNOME session if needed. Background clipboard notifications are not provided to an inactive native app on Wayland without the extension.

### Tray icon is missing

Enable GNOME's AppIndicator/KStatusNotifierItem support. Then check that Forclip is still running and that the Shell extension has loaded.

### A copied item is rejected or disappears

It may exceed the per-item or memory-lock limits, use an unsupported image encoding, or have expired under the retention setting. Check the status message and try a smaller synthetic sample.

### Completion does not read or insert text

Confirm the extension is active, the target app exposes accessible editable text, the text is within 64 KiB, and the shortcut is not assigned elsewhere. The one-use copy may have expired or already been consumed.

### Settings are not restored after restart

Check that your user can write to `~/.config/forclip/settings.ini` and that `XDG_CONFIG_HOME` points to the expected directory. The file stores only preferences, never clipboard content.

### DNF refuses to install the package

If a newer Forclip version is installed, DNF may treat this RPM as a downgrade. Remove the newer package first or use DNF's explicit downgrade option after reviewing the package version.

## 10. Frequently asked questions

**Does Forclip save clipboard history to disk?** No. The native app keeps its history in session memory. Only user preferences (settings and whether Forclip opens at login) are persisted in the XDG config directory.

**Does Privacy mode stop every application from reading the clipboard?** No. It pauses Forclip's history capture and empties the current clipboard after the selected interval. Another application may read clipboard contents before the clear happens, and desktop components may retain copies.

**Does Privacy mode disable one-time completion?** No. Completion uses a separate buffer and timeout. That means a selection copied with Ctrl+Alt+C remains available until use or its own expiry, even while Privacy mode is active.

**Does Forclip detect passwords automatically?** No. It honors a password-manager MIME marker when provided by the source application. It does not inspect text for password patterns.

**Why do I need the Shell extension?** It provides background clipboard notifications and GNOME-integrated shortcuts/tray behavior that a native Wayland app cannot reliably get by itself while inactive.

**Where can I get help?** Use [GitHub Issues](https://github.com/abismalmx/Forclip/issues) for ordinary support. Never attach clipboard contents or credentials. Use the private vulnerability reporting path in `SECURITY.md` for security issues.
