<div align="center">

<img src="native/data/icons/256x256/apps/io.github.abismalmx.Forclip.png" alt="Forclip logo" width="160" />

<h1>Forclip — Clipboard History for GNOME</h1>

[![Version](https://img.shields.io/badge/Version-1.1.0-7353ba)](dist/forclip-1.1.0-1.fc45.x86_64.rpm)
[![Fedora](https://img.shields.io/badge/Fedora-45-51a2da?logo=fedora&logoColor=white)](native/packaging/forclip.spec)
[![GNOME Shell](https://img.shields.io/badge/GNOME%20Shell-51%2B-4a86cf?logo=gnome&logoColor=white)](native/shell/forclip@abismalmx.github/metadata.json)
[![License](https://img.shields.io/badge/License-PolyForm%20Noncommercial%201.0.0-2b6cb0)](LICENSE)
[![Security review](https://img.shields.io/badge/Security-Focused%20Review-7656a8?logo=shieldsdotio&logoColor=white)](SECURITY.md)

**Clipboard history with privacy controls for GNOME.**  
*Keep recent text and images for the current session, then restore what you need.*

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

Forclip keeps clipboard history in the current session so you can find and restore an earlier copy. It can retain text and images, apply age and count limits, and pause history capture in Privacy mode. The history is temporary: it is not loaded again after Forclip quits.

The native GTK 4/libadwaita application works with its window active. The packaged GNOME Shell extension adds background capture on Wayland, tray integration, background restore/clear, and one-use text completion through AT-SPI. Enable **Forclip — Clipboard Privacy** in GNOME Extensions when it has not activated automatically.

## Capabilities

- Search and restore recent clipboard entries with text previews or image thumbnails.
- Set history retention and a maximum entry count.
- Pause history capture and clear clipboard copies after a configurable privacy interval.
- Clear history on supported GNOME screen-lock or session-end events.
- Use **Ctrl+Alt+C** and **Ctrl+Alt+V** for a one-time accessible text copy/insertion when the Shell extension is active.
- Keep Forclip in the tray after closing its window.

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
