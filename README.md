<div align="center">

<img src="native/data/icons/256x256/apps/io.github.abismalmx.Forclip.png" alt="Forclip logo" width="160" />

<h1>Forclip — Clipboard History for GNOME</h1>

[![Version](https://img.shields.io/badge/Version-1.1.0-7353ba)](dist/forclip-1.1.0-1.fc45.x86_64.rpm)
[![Fedora](https://img.shields.io/badge/Fedora-45-51a2da?logo=fedora&logoColor=white)](native/packaging/forclip.spec)
[![GNOME Shell](https://img.shields.io/badge/GNOME%20Shell-51%2B-4a86cf?logo=gnome&logoColor=white)](native/shell/forclip@abismalmx.github/metadata.json)
[![License](https://img.shields.io/badge/License-PolyForm%20Noncommercial%201.0.0-2b6cb0)](LICENSE)
[![Security review](https://img.shields.io/badge/Security-Focused%20Review-7656a8?logo=shieldsdotio&logoColor=white)](SECURITY.md)

**Search and restore text and image copies from your current GNOME session.**<br />
*Pause capture with Privacy mode; enable the Shell extension for background capture and one-time text completion.*

**Created by Anthony Rios Licea (abismalmx).**

<strong>English</strong> | <a href="README.es.md">Español</a>

<p>
  📖 <strong>User Guide:</strong> <a href="USER_GUIDE.md">English</a> &bull; <a href="USER_GUIDE.es.md">Español</a>
  &nbsp;&bull;&nbsp;
  💻 <strong>Developer Guide:</strong> <a href="DEVELOPER_GUIDE.md">English</a> &bull; <a href="DEVELOPER_GUIDE.es.md">Español</a>
  <br />
  🛡️ <strong>Security:</strong> <a href="SECURITY.md">English</a> &bull; <a href="SECURITY.es.md">Español</a>
</p>

</div>

---

## What Forclip does

Forclip is a session-only clipboard history for GNOME. It keeps copied text and images in memory so you can search earlier entries, inspect previews, and restore a copy when you need it. Set how long entries remain and how many to keep. Quitting Forclip clears its history; only the optional “open at login” preference is saved.

The project has two parts with different jobs:

| Part | What it does |
| --- | --- |
| Native GTK 4/libadwaita app | Shows and searches history, previews entries, restores or removes copies, and provides settings. It can capture while its window is active. |
| GNOME Shell extension | Adds live background capture on Wayland, the tray menu, background restore/clear, and one-time text completion through AT-SPI. It is included in the RPM and can be enabled in GNOME Extensions. |

On Wayland, a native app does not receive every clipboard change while inactive. With the extension disabled, bring Forclip forward or use **Capture now** to capture. With it enabled, the extension can keep the history current while the app is in the tray.

## History and privacy controls

- **History retention:** 5 minutes by default; configurable from 1–1440 minutes or 1–86,400 seconds.
- **Maximum entries:** 50 by default, configurable from 1 to 500; a separate 64 MiB logical history limit also applies.
- **Privacy mode:** clears Forclip's current history and pauses history capture. Its 5-second default timeout (1–60 seconds) controls when the current system clipboard copy is cleared. This does not stop another app from reading the clipboard before the timeout.
- **Clear on lock or session end:** enabled by default when Forclip receives a supported GNOME session signal.
- **One-time text completion:** with the extension active, **Ctrl+Alt+C** captures selected accessible text and **Ctrl+Alt+V** inserts it into another accessible text field. The separate buffer holds up to 64 KiB and expires after 5 seconds by default (1–60 seconds). It remains available during Privacy mode until used or expired.

Forclip is not a password manager and does not scan text to guess whether it is sensitive. It honors a password-manager MIME marker only when the source application publishes it. Read the [user guide](USER_GUIDE.md) for complete steps and troubleshooting, and [SECURITY.md](SECURITY.md) for the privacy model and its limits.

## Requirements

- Fedora with GNOME Shell 51 or later.
- Runtime libraries and services declared in [`native/packaging/forclip.spec`](native/packaging/forclip.spec), including GTK 4, libadwaita, glycin loaders, bubblewrap, and AT-SPI.
- GNOME AppIndicator/KStatusNotifierItem support for the tray.
- Podman to use the supplied source build script.

Without the Shell extension, Wayland does not notify a background native application about every clipboard change. Capture then occurs while Forclip is active or when you press **Capture now**.

## Build and install

The publication folder includes the unsigned Fedora 45 RPM in `dist/`. Verify its checksum and install it:

```bash
cd dist
sha256sum -c SHA256SUMS
sudo dnf install ./forclip-1.1.0-1.fc45.x86_64.rpm
```

To build the RPM yourself from the project root on Fedora with Podman:

```bash
./native/scripts/build-rpm.sh
```

The build command creates the RPM in a Fedora 45 container and runs the native `test-core` checks. The package is unsigned; the script downloads build dependencies from Fedora repositories. For manual prerequisites, package details, and installation behavior, see [`native/README.md`](native/README.md).

## How clipboard privacy works

Forclip stores its own history and completion data in memory, applies input limits, requests locked memory for sensitive buffers, and wipes the buffers it owns when they are removed. Privacy mode pauses history capture and clears current clipboard data after its configured delay. A restored clipboard item has to be available to other applications for paste to work.

Forclip cannot control copies retained by GTK, GNOME Shell, the compositor, source/target applications, or the operating system. A password-manager MIME marker is honored when the sending application exposes it; Forclip does not inspect text to guess whether it is a password. Read [`SECURITY.md`](SECURITY.md) for the security model, audit evidence, scan scope, and known limits.

## Development

The active C application is under [`native/src/`](native/src/); the active Shell extension is under [`native/shell/forclip@abismalmx.github/`](native/shell/forclip@abismalmx.github/). Build logic and RPM rules are in `native/scripts/` and `native/packaging/`. [`native/tests/test-core.c`](native/tests/test-core.c) is run by the RPM build script. Root-level JavaScript files and `tests/` belong to the retired extension and are not part of the active RPM build.

The GitHub repository includes a CodeQL workflow for C/C++ and JavaScript and a Renovate config adapted from MySecret. Both CodeQL jobs have completed successfully; the repository currently has no code-scanning alerts. Dependabot alerts and secret scanning are enabled, and no alerts are currently reported. The Renovate configuration is ready, but Renovate has not yet opened an onboarding or update PR for Forclip; the existing Renovate app installation must include this repository. Renovate can update the pinned GitHub Actions, but there are no package manifests or lockfiles, and it does not update Fedora system requirements in the RPM spec. The existing manual security audit is focused on clipboard and D-Bus flows; it is not a general GNOME audit.

## Support

Use [GitHub Issues](https://github.com/abismalmx/Forclip/issues) for ordinary support. Include Fedora/GNOME versions and safe reproduction steps. Never attach clipboard contents, passwords, tokens, or private data. Follow the private vulnerability reporting path in [`SECURITY.md`](SECURITY.md) for security reports.

## License and attribution

The current project source, including its original code, documentation, and Forclip artwork, is licensed under [PolyForm Noncommercial 1.0.0](LICENSE). Commercial use requires prior explicit written permission from Anthony Rios Licea (abismalmx); request it at [abismalmx.splurge748@8shield.net](mailto:abismalmx.splurge748@8shield.net). A request alone is not permission. Earlier copies published under GPL-2.0-or-later retain the rights granted under that license. This includes the Forclip 1.1.0 RPM currently in `dist/`, which was distributed with GPL-2.0-or-later terms. This license change applies to the current source revision and future releases distributed under these terms. PolyForm Noncommercial is a source-available noncommercial license, not an OSI-approved Open Source license. See [`COMMERCIAL-LICENSING.md`](COMMERCIAL-LICENSING.md).
