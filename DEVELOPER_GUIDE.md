# Forclip — Developer and Architecture Guide

[Español](DEVELOPER_GUIDE.es.md) · [User guide](USER_GUIDE.md) · [Security policy](SECURITY.md)

This guide is for contributors changing, building, reviewing, or packaging Forclip 1.1.0. It describes the current native application and active Shell extension from the checked-in project files. Older root-level JavaScript modules are a retired extension implementation and are not included in the current RPM build.

## Contents

1. [Project orientation](#1-project-orientation)
2. [Repository anatomy](#2-repository-anatomy)
3. [Runtime topology](#3-runtime-topology)
4. [Clipboard capture and history](#4-clipboard-capture-and-history)
5. [Privacy and expiry flows](#5-privacy-and-expiry-flows)
6. [GNOME Shell extension and D-Bus](#6-gnome-shell-extension-and-d-bus)
7. [Memory and input boundaries](#7-memory-and-input-boundaries)
8. [Build, test, and package](#8-build-test-and-package)
9. [Configuration and persistent data](#9-configuration-and-persistent-data)
10. [Contribution playbook](#10-contribution-playbook)
11. [Security invariants](#11-security-invariants)
12. [Current gaps and troubleshooting](#12-current-gaps-and-troubleshooting)

## 1. Project orientation

Forclip has two cooperating runtime components:

1. The native GTK 4/libadwaita application owns the history model, user interface, settings window, clipboard access while active, secure buffers, and tray D-Bus interfaces.
2. The GNOME Shell extension runs inside GNOME Shell. It supplies background clipboard notifications, clipboard writes/clears when required on Wayland, tray hosting, and accessibility-based one-time text completion.

The extension is optional for basic window-driven use, but background Wayland clipboard behavior depends on it. The native app and extension communicate over the session bus. The RPM package installs the native executable, desktop metadata/icons, and extension files.

### What is current and what is historical

| Path | Status | Purpose |
| --- | --- | --- |
| `native/src/` | Active | Native C app and security-sensitive helpers. |
| `native/shell/forclip@abismalmx.github/` | Active | GNOME Shell extension packaged with the app. |
| `native/data/` | Active | Desktop entry, AppStream data, icons. |
| `native/packaging/forclip.spec` | Active | RPM dependencies, build/install rules, changelog. |
| `native/scripts/build-rpm.sh` | Active | Podman-based Fedora build and test runner. |
| Root `extension.js`, `clipboard.js`, `history.js`, `indicator.js`, `prefs.js`, `memory.js`, `schemas/`, `tests/` | Retired | Earlier GNOME Shell extension retained as historical source; not installed by the active RPM script. |

## 2. Repository anatomy

```text
Forclip/
├── native/
│   ├── src/
│   │   ├── main.c          # GApplication, UI, clipboard orchestration, settings, D-Bus glue
│   │   ├── history.c/.h    # Bounded, expiring in-memory entries
│   │   ├── secure.c/.h     # Locked mappings, buffer growth, wiping, process hardening
│   │   ├── util.c/.h       # MIME, text, image metadata, and retention helpers
│   │   ├── tray.c/.h       # StatusNotifierItem and D-BusMenu
│   │   └── autocomplete.c/.h # AT-SPI read/insert helpers
│   ├── shell/forclip@abismalmx.github/
│   │   ├── extension.js    # Clipboard bridge, privacy timer, shortcuts
│   │   └── metadata.json   # Shell extension identity and supported version
│   ├── data/               # .desktop, AppStream metadata, hicolor icons
│   ├── tests/test-core.c   # Native security/history/utility tests
│   ├── packaging/forclip.spec
│   └── scripts/build-rpm.sh
├── auditor-security/REPORTE_AUDITORIA_SEGURIDAD.md
├── LICENSE
├── README.md / README.es.md
├── USER_GUIDE*.md
├── DEVELOPER_GUIDE*.md
└── SECURITY*.md
```

There is no npm/package manifest, lockfile, Cargo manifest, or other declared third-party dependency graph. Native runtime and build dependencies are system packages in the RPM spec and build script.

## 3. Runtime topology

```text
Clipboard owner ── GDK / GNOME Shell extension ── session D-Bus ── native app
                                                                  ├─ secure history
                                                                  ├─ GTK/libadwaita UI
                                                                  └─ StatusNotifierItem / D-BusMenu
Focused app ── GNOME Shell accelerator + AT-SPI ── session D-Bus ── one-use buffer
```

The native process is a single `GApplication`. `forclip_startup()` initializes process restrictions, the history model, session-bus watches/objects, and clipboard listeners; `forclip_activate()` presents the main window. The default values in `main.c` are 5 minutes retention, 50 entries, 5 seconds privacy, and 5 seconds completion.

Without the extension, GDK can notify the app of clipboard changes while the app is active, but Wayland does not provide reliable background change notifications to an ordinary native client. With the extension, Shell reads clipboard MIME content and sends accepted content to Forclip over D-Bus. The native side rechecks sizes and validates bytes before storing them.

## 4. Clipboard capture and history

1. `request_capture()` selects a supported MIME and begins an asynchronous GDK read.
2. Input is bounded before allocation/decoding: text is at most 1 MiB; images are at most 4 MiB.
3. Text must be strict UTF-8 and contain no NUL. PNG/JPEG dimensions are parsed and limited before image decoding; pixel count is capped at 16 megapixels and either dimension at 32,768.
4. The image path uses GdkPixbuf/glycin to create a bounded thumbnail representation.
5. `history_add()` stores the owned `SecureBuf`, deduplicates according to its model, and prunes for age, entry count, or the 64 MiB logical cap.
6. UI and tray updates use previews. The tray limits display to eight recent entries; history itself can retain up to 500.

`history.c` owns entry lifetime and calls secure-buffer cleanup on removal, pruning, clear, or model destruction. Keep MIME and data ownership explicit: callers must not free a buffer after successful transfer to the history model.

## 5. Privacy and expiry flows

Privacy mode is session state, not a persisted preference. Enabling it clears history, pauses native capture, and asks the Shell extension to clear/replace clipboard ownership and enforce per-copy expiry when available. A clipboard copy is cleared after 1–60 seconds (5 seconds by default). If the extension is unavailable, the app uses its native clipboard path where possible. Disabling privacy clears the last private clipboard copy before normal capture resumes.

Changing privacy timeout recalculates the current item expiry relative to its original copy timestamp; it does not restart the item clock. Lock-screen and session-end handlers clear history and clipboard when the app receives the corresponding supported GNOME session signals. Closing the window hides it; quitting tears down timers, watches, D-Bus registrations, and owned buffers.

One-time completion is independent of Privacy mode. The native app accepts shortcut requests, checks caller identity and request timestamp, reads or inserts through AT-SPI, and holds at most 64 KiB in its secure buffer. It expires after 1–60 seconds, defaults to 5 seconds, and is cleared on use, timeout, supported lock/session end, or shutdown.

## 6. GNOME Shell extension and D-Bus

The active extension is `native/shell/forclip@abismalmx.github/extension.js`. It exports the privacy/clipboard service and requests actions from the native app. During capture it filters unsupported/sensitive MIME types and caps payloads; the native app independently checks the sender and validates payload data.

Security-relevant D-Bus controls in the native app:

- Tray `com.canonical.dbusmenu` and `org.kde.StatusNotifierItem` method calls are allowed only when the sender is the current owner of `org.gnome.Shell`.
- Clipboard ingestion requires the sender to own both the Forclip privacy bus name and `org.gnome.Shell`, which matches the extension running inside Shell.
- Completion requests check sender identity and reject stale/future timestamps outside the accepted window.

The security audit records tests of forged local clients and an accepted simulated Shell host. Preserve authorization at each exported method; do not assume a well-known D-Bus name alone proves the process identity.

## 7. Memory and input boundaries

`secure.c` uses anonymous `mmap` regions and requires `mlock()` success. It requests `MADV_DONTDUMP` and, where available, `MADV_WIPEONFORK`, wipes the full mapping through volatile writes, then unlocks and unmaps it. Buffer growth allocates a new locked mapping, copies the live bytes, and wipes the old mapping. Failure to lock memory fails the allocation rather than silently using an unprotected mapping.

At startup, `secure_runtime_init()` requests `RLIMIT_CORE=0`, `PR_SET_DUMPABLE=0`, `PR_SET_NO_NEW_PRIVS`, and `umask(077)`. Several calls are best-effort in current code; documentation must say “requests/attempts” rather than claim the kernel accepted every control. GTK strings, pixbufs, compositor state, and accessibility providers can create copies outside `SecureBuf` ownership.

`util.c` owns shared MIME matching, sensitive marker recognition, strict UTF-8 validation, previews, and retention conversion/range helpers. Do not broaden image formats without updating size/dimension checks and tests.

## 8. Build, test, and package

### Build command

From the project root on a host with Podman:

```bash
./native/scripts/build-rpm.sh
```

The script starts a Fedora 45 container, installs the compiler and development packages, stages only files listed by the script, builds the RPM through `rpmbuild`, compiles the native test binary, runs it, and writes generated files to `dist/` and `native/build/`. It needs access to Fedora package repositories unless the image/cache already contains required packages. It does not sign the RPM. The script's packaging stage currently copies `README.md` and `LICENSE`; check it if the project README layout or required release files change.

### Native test evidence

`native/tests/test-core.c` covers secure memory, validation/utility behavior, and history limits. The RPM `%check` and build script compile and execute this binary. The existing security report records 4,180 successful assertions for the reviewed 1.1.0 binary. Do not describe that count as coverage of every UI, GTK, Shell-extension, or D-Bus path. The root `tests/` directory tests the retired JavaScript implementation and is not run by the current RPM script.

### Package contents and release

`native/packaging/forclip.spec` installs `/usr/bin/forclip`, desktop/AppStream/icon files, the GNOME extension, and its docs. It declares system dependencies and compiler/linker hardening flags. The publication root includes `.github/workflows/codeql.yml` for C/C++ and JavaScript and `renovate.json` adapted from the configuration in MySecret. Renovate groups GitHub Actions updates, pins action references to digests, waits three days for ordinary releases, and allows vulnerability PRs outside the weekly schedule. Its GitHub alert integration requires Dependabot alerts and the dependency graph to be enabled, and the app to have read access; no supported package manifests are present here, so package vulnerability PR coverage is not established. Renovate's OSV alert option is experimental and has no supported direct dependency to scan in this tree. The unpinned Fedora packages in the RPM spec are not automatically updated by this config. There is no general CI or release workflow and no automated RPM signing. The workflow/config cannot run until this folder is uploaded to a GitHub repo and the Renovate app is enabled for that repository.

`codeql.yml` is an advanced CodeQL setup workflow. Once uploaded, do not also enable GitHub's default CodeQL setup for the same languages unless the advanced workflow is removed; running both creates duplicate code-scanning configurations.

## 9. Configuration and persistent data

Retention, maximum entries, privacy state, privacy timeout, and completion timeout are in-memory session settings. The application writes a per-user XDG autostart `.desktop` entry only when the user enables **Open Forclip at login**. Clipboard history and completion buffers are not intentionally written to disk. The operating system, GTK, GNOME Shell, AT-SPI, glycin loader, and other desktop processes are outside the app's complete control.

## 10. Contribution playbook

| Change | Primary files | Keep in sync |
| --- | --- | --- |
| Clipboard validation or image limits | `native/src/main.c`, `native/src/util.c` | `native/tests/test-core.c`, user/security docs, extension cap if relevant |
| Buffer ownership/wiping | `native/src/secure.c`, `native/src/history.c` | Tests and security guide; inspect every error/early-return path |
| Privacy timer behavior | `native/src/main.c`, `native/shell/.../extension.js` | User guide, security report, expiry tests |
| Tray actions or authorization | `native/src/tray.c` | D-Bus regression coverage and focused audit report |
| Shell shortcuts/AT-SPI | `native/shell/.../extension.js`, `native/src/autocomplete.c`, `native/src/main.c` | Completion timeout docs, error cases, extension syntax check |
| RPM/runtime dependency | `native/packaging/forclip.spec`, `native/scripts/build-rpm.sh` | Build requirements, package contents, install docs |
| User-visible behavior | `native/src/main.c`, `native/README.md` | Both user-guide languages and AppStream data where applicable |

Prefer narrow changes with a specific regression case. Keep the working UI/session behavior clear, retain least privilege, and document controls that are best-effort separately from verified outcomes.

## 11. Security invariants

1. Never silently fall back from locked buffers to ordinary heap storage for clipboard payload ownership.
2. Apply the input limits before unbounded allocation or image decode; validate again at the native boundary even if Shell checks first.
3. Reject text that is invalid UTF-8 or contains NUL.
4. Clear every owned buffer on remove, expiry, replacement, shutdown, and relevant session events.
5. Keep privacy mode's history pause and clipboard expiry semantics distinct from one-time completion's own expiry.
6. Authorize each tray/clipboard/completion D-Bus request at the method boundary; test both denied callers and the expected host.
7. State the limits of clipboard clearing plainly: other processes may already have copied data.
8. Do not add network, persistence, or shell execution claims without checking the implementation and packaging.

## 12. Current gaps and troubleshooting

- The CodeQL workflow and Renovate config are prepared in the publication root, but no remote workflow run or Renovate PR exists until the project is hosted and the bot is enabled for that repository. GitHub secret-scanning, Dependabot alert, private vulnerability reporting, and notification settings also require a remote repository and supported repository plan/settings.
- The existing audit is focused, not a general security audit. It says the extension was syntax checked and its D-Bus flow simulated, but not exercised inside a real GNOME Shell lab session.
- The report says interactive timeout changes were reviewed in code but not specifically tested end to end.
- The app's current implementation targets GNOME Shell 51+ in the extension metadata/spec; do not claim compatibility beyond what was verified.
- The icon assets have no separate provenance/credit record in the project files. Resolve rights before public release.

If RPM build fails, check Podman access, Fedora repository reachability, and the native development package list in the script/spec. If the extension does not appear after install, validate its UUID and restart the GNOME session. If D-Bus tests unexpectedly fail, check ownership of `org.gnome.Shell` in the test session rather than weakening sender checks.
