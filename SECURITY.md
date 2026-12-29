# Forclip — Security Architecture and Reporting Policy

[Español](SECURITY.es.md) · [User guide](USER_GUIDE.md) · [Developer guide](DEVELOPER_GUIDE.md)

This document describes the security behavior found in Forclip 1.1.0 source, the scope of the available focused audit, and known limits. It is not a claim that the app, GNOME, or every dependency has received a complete security audit.

## Contents

1. [Security goals and threat assumptions](#1-security-goals-and-threat-assumptions)
2. [Data flow and storage](#2-data-flow-and-storage)
3. [Implemented protections](#3-implemented-protections)
4. [Audit evidence](#4-audit-evidence)
5. [Known limitations and residual risks](#5-known-limitations-and-residual-risks)
6. [Publication audit scope](#6-publication-audit-scope)
7. [Report a vulnerability](#7-report-a-vulnerability)
8. [Response process](#8-response-process)

## 1. Security goals and threat assumptions

Forclip aims to reduce accidental exposure of clipboard history and one-use completion text in the current desktop session. It limits accepted input, protects the memory buffers it owns, clears those buffers on relevant lifecycle events, and restricts selected D-Bus actions to the GNOME Shell host.

The design assumes a trusted local desktop session and the normal GNOME/Wayland/X11 process model. It does not defend against a compromised kernel, root or same-user process with sufficient debugging/accessibility rights, a malicious GNOME Shell or compositor, a compromised source/target application, or data already copied by another process. Forclip is not a cryptographic vault: it does not encrypt clipboard entries at rest because it does not intentionally persist them.

## 2. Data flow and storage

### Clipboard history

An application offers clipboard MIME content through GDK or GNOME Shell. With the extension active, the Shell extension can read supported clipboard content while Forclip is in the background and send it through the session bus. The native app validates the sender, MIME type, text/image size, text encoding, and image dimensions before placing accepted content into its history model. The app renders previews in GTK and may send recent previews to the tray host.

The history is session memory. The native app does not intentionally write clipboard history, thumbnails, or a clipboard log to disk. The only persistent preference found in the native app is the per-user XDG autostart entry when the user enables startup behavior.

### One-time completion

The Shell extension observes the user shortcut and requests AT-SPI selection read or insertion through the session bus. The app keeps a single bounded selection in memory for its configured timeout. It is independent of clipboard history and remains available during Privacy mode until consumed or expired.

### Network and external components

No project network or telemetry implementation was found in the reviewed native app and extension source. Runtime behavior still relies on operating-system services and libraries, including GNOME Shell, GTK, GDK, GLib/GIO, AT-SPI, GdkPixbuf/glycin, and bubblewrap. The RPM build script downloads packages from configured Fedora repositories while building.

## 3. Implemented protections

| Area | Implementation observed | Practical limit |
| --- | --- | --- |
| Owned secret buffers | Anonymous `mmap`; `mlock()` must succeed; requests `MADV_DONTDUMP` and, where supported, `MADV_WIPEONFORK`; volatile overwrite before unlock/unmap. | Only buffers under Forclip ownership. GTK, GDK, compositor, and other apps may make copies. Kernel memory-lock limits can prevent capture. |
| Process startup | Requests `RLIMIT_CORE=0`, `PR_SET_DUMPABLE=0`, `PR_SET_NO_NEW_PRIVS`, and `umask(077)`. | Several calls are best-effort; the app cannot guarantee every kernel setting was accepted. |
| Input bounds | Text 1 MiB; image payload 4 MiB; 16 megapixels and 32,768 pixels per side; history logical limit 64 MiB; entry count 1–500. | Limits reduce resource exposure but do not establish that all library parsing is free of defects. |
| Text/image validation | Strict UTF-8, rejects NUL; PNG/JPEG dimensions validated before decoding; bounded image thumbnail path using GdkPixbuf/glycin. | Depends on supported MIME and decoder behavior. Other MIME formats can be rejected. |
| Password-manager marker | Honors `x-kde-passwordManagerHint` when the source exposes it. | The source must supply the marker; no heuristic scans text for secrets. |
| D-Bus tray | Menu and StatusNotifierItem methods require the current owner of `org.gnome.Shell`. | GNOME Shell and the tray host remain trusted components. |
| D-Bus clipboard ingestion | Sender must own both Forclip's privacy name and `org.gnome.Shell`. | This is local session authorization, not protection from a compromised Shell process. |
| Completion requests | Checks caller identity and request timestamp; one-use buffer is bounded and expires. | AT-SPI exposes information according to desktop/app behavior and can create external copies. |
| Image isolation | Uses the glycin loader path with bubblewrap as a declared runtime dependency. | Confinement details and behavior depend on installed platform packages/configuration. |

There is no application cryptographic primitive for clipboard content: Forclip uses memory-management and process controls, not encryption. `mlock()` protects the app-owned region from ordinary swapping while the lock holds; it does not encrypt RAM or other copies.

## 4. Audit evidence

The detailed report is [`auditor-security/REPORTE_AUDITORIA_SEGURIDAD.md`](auditor-security/REPORTE_AUDITORIA_SEGURIDAD.md). It covers a specific local threat: clipboard theft and abuse of privacy/completion flows through D-Bus and the tray.

| Evidence | Reported result | Scope boundary |
| --- | --- | --- |
| Tray D-Bus authorization | A prior unauthorized menu/action issue was corrected; forged local caller requests were denied and a simulated Shell host was accepted. | Focused D-Bus methods and synthetic data. |
| Extension identity | A prior extension-name spoofing issue was corrected by requiring ownership of both relevant bus names. | Isolated session-bus test; no general GNOME Shell review. |
| Privacy/completion behavior | Completion remains available in Privacy mode and uses its own timeout; a default-timeout test was reported. | Interactive timeout changes were reviewed in source but not specifically tested end to end. |
| Native tests | The report records 4,180 passing assertions in `test-core`. | Not coverage of every UI, library, D-Bus, Shell, or operating-system path. |
| Extension validation | JavaScript syntax was checked; selected bus flows were simulated. | The extension was not exercised inside a real GNOME Shell laboratory session. |
| Test containment | Synthetic canary data in a temporary Fedora 45 Podman environment with no network, read-only source mount, and restricted container settings. | Evidence applies to those reported test runs and inputs. |

The report explicitly says it is not a general audit of the entire app or GNOME/AT-SPI. Findings marked fixed are the report's observed result, not proof that no further issues exist.

## 5. Known limitations and residual risks

- Any application able to read the current clipboard may read content before Privacy mode clears it. Restored entries must be visible to applications for paste to work.
- GTK, GDK, GNOME Shell, compositor, accessibility services, source/target apps, and the OS may retain temporary copies that Forclip cannot wipe.
- AT-SPI can expose selections or editable text according to the accessibility interfaces applications provide. The security report did not audit the hidden Forclip window's AT-SPI exposure in depth.
- Password-manager protection depends on the source application publishing the recognized MIME marker. X11/GDK may filter the marker; the report observed a “format not supported” path in that case.
- Locked memory is limited by OS policy. Allocation may fail or the app may prune older entries to make room.
- No real GNOME Shell lab validation of the extension was documented in the focused report.
- The inspected app targets GNOME Shell 51 or later; behavior on other desktop shells or versions is not established by this evidence.

## 6. Publication audit scope

The public repository is [abismalmx/Forclip](https://github.com/abismalmx/Forclip). This section records checks performed on the published Git repository and GitHub settings on 2026-12-28 (America/Mexico_City):

- Gitleaks 8.30.1 scanned the publication Git history (one commit) and reported no leaks.
- TruffleHog 3.101.0 scanned the publication Git history (one commit) and reported zero verified and zero unverified secret results.
- GitHub secret scanning and push protection are enabled. The repository had zero secret-scanning alerts when checked.
- Dependabot alerts and private vulnerability reporting are enabled. The repository had zero Dependabot alerts when checked. This is not a guarantee that every system package has a GitHub dependency graph entry.
- The CodeQL workflow completed successfully for both C/C++ and JavaScript/TypeScript. The repository had zero code-scanning alerts when checked: [workflow run](https://github.com/abismalmx/Forclip/actions/runs/52428911112).
- Renovate configuration is present and adapted from MySecret. No Renovate onboarding or update pull request had appeared for Forclip at the time of review, so automated Renovate updates are not yet confirmed active. The existing Renovate GitHub App installation must include this repository. Renovate can update pinned GitHub Actions; there are no package manifests or lockfiles, and Fedora system requirements in the RPM spec are outside this configuration's update coverage.
- OSV-Scanner 2.8.1 found no recognized package sources in the publication tree. No application dependency manifest or lockfile was available for an OSV dependency graph assessment.

These results describe the tools and repository state at the time checked. Zero alerts or scan findings do not prove the absence of vulnerabilities, and do not cover dependencies that are not represented in supported manifests or workflows.

## 7. Report a vulnerability

When Forclip is hosted on GitHub and private vulnerability reporting is enabled, use the repository's **Report a vulnerability** option. Until then, send a private report through a maintainer contact channel you already know. Do not publish exploit details first or attach real clipboard content.

Include:

- Forclip version and Fedora/GNOME versions.
- Affected component and likely impact.
- Safe reproduction steps using synthetic clipboard data.
- Whether the issue is reproducible with the GNOME Shell extension enabled.

Never send passwords, tokens, private files, or real clipboard contents in a report. If you are unsure whether data is sensitive, omit it.

## 8. Response process

The maintainer should acknowledge a private report, reproduce it using synthetic data, identify affected versions and scope, and prepare a fix with regression coverage. The reporter and maintainer should coordinate disclosure timing. Once a fix or mitigation is available, publish an advisory with affected versions, impact, and upgrade guidance. Keep exploit details and user data out of public issue comments until disclosure is coordinated.
