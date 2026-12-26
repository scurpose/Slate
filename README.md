<p align="center">
  <a href="https://scurpose.github.io/Slate/"><img src="docs/images/slate.svg" alt="Slate — Batch app installer for Windows" width="100%"></a>
</p>

<p align="center">
  <strong>Download and install your Windows apps in one batch.</strong><br>
  Pick the apps you want, review the disk space they need, and save your list for the next Windows reinstall.
</p>

<p align="center">
  <a href="https://github.com/scurpose/Slate/releases/latest/download/Slate.exe"><img src="docs/images/download.svg" width="250" height="48" alt="Download Slate.exe"></a>
</p>

<p align="center">
  Windows 10 &amp; 11 x64 &nbsp;·&nbsp; Single portable EXE &nbsp;·&nbsp; English &amp; Russian
</p>

<p align="center">
  <a href="https://scurpose.github.io/Slate/"><strong>Website</strong></a> &nbsp;·&nbsp;
  <a href="https://github.com/scurpose/Slate/releases/latest">Latest release</a> &nbsp;·&nbsp;
  <a href="https://scurpose.github.io/Slate/#apps">Build an app list</a> &nbsp;·&nbsp;
  <a href="#screenshots">Screenshots</a> &nbsp;·&nbsp;
  <a href="https://github.com/scurpose/Slate/issues/new?template=app-request.yml">Request an app</a>
</p>

[![Slate on Windows with Firefox, Telegram and Discord selected for installation](docs/images/catalog.png)](docs/images/catalog.png)

## Set up a fresh PC

1. [Download Slate.exe](https://github.com/scurpose/Slate/releases/latest/download/Slate.exe) and run it. Slate checks for WinGet in the background and tries to set it up if it is missing.
2. Pick apps from **Essentials**, search the full catalog, or open **Runtimes** for DirectX, Visual C++ and .NET.
3. Click **Install** to review your list in **Selected**. Uncheck anything you no longer need, then click **Install** there to start. You can keep browsing while the queue runs.

**Planning a reinstall?** [Build a list in your browser](https://scurpose.github.io/Slate/#apps) and click **Save list**, or press <kbd>Ctrl</kbd> + <kbd>S</kbd> in Slate before starting the queue. Keep `Slate.txt` on a USB drive or another disk. On the new PC, press <kbd>Ctrl</kbd> + <kbd>O</kbd> in Slate to load it. Slate skips apps it already recognizes.

## What's in the catalog?

Choose from **318 entries across 20 categories**, including Chrome, Firefox, Discord, 7-Zip, VLC, OBS Studio, Steam, Git and VS Code. Separate runtime versions and architectures count as individual entries.

| Source | Entries | What happens after you confirm |
| --- | ---: | --- |
| WinGet and Microsoft Store | 285 | Slate queues the installers. Windows or the publisher may ask for approval. |
| GitHub releases and direct downloads | 10 | Slate saves the file in `Downloads\Slate`. Open the folder to run or extract it. |
| Websites | 23 | Slate opens the relevant page for manual setup, licensing or device selection. |

[Browse every app by category and source →](docs/CATALOG.md)

## Screenshots

Click a screenshot to see it at full size. The examples use a sample app list and fictional user paths.

| Review your selection | Install game and app runtimes |
| --- | --- |
| [![Selected apps with checkboxes and disk estimates](docs/images/selection.png)](docs/images/selection.png) | [![Runtime groups for DirectX, Visual C++ and .NET](docs/images/runtimes.png)](docs/images/runtimes.png) |
| Check the estimated size of each app and remove items from the queue. | Turn groups on or off, then review individual packages before installing. |

<details>
<summary><strong>On this PC</strong> · Find installed apps, open folders and uninstall</summary>

[![Installed apps with their locations and removal controls](docs/images/on-pc.png)](docs/images/on-pc.png)

Slate checks Windows app registrations, common install paths and WinGet. Press <kbd>F5</kbd> to scan again. The folder button opens a location. The trash button asks before removing anything. After a supported uninstall, Slate can offer to clean up known leftovers. Review the paths before deleting profiles or settings.

</details>

## Before you install

- **Requirements** — Windows 10 or 11 x64 and internet access for downloads. Slate itself runs without a separate .NET or Visual C++ installation. On managed PCs, Windows policies may prevent WinGet setup.
- **Sources** — Right-click an app to see its source. Slate checks the Microsoft signatures on App Installer packages and verifies GitHub asset hashes when the release provides them. The [release page](https://github.com/scurpose/Slate/releases/latest) lists the SHA-256 of Slate.exe.
- **Disk space** — Sizes are estimates. Installer versions, optional components and shared dependencies can change the final footprint.
- **Runtimes** — Choose older versions only when an application needs them. Some legacy releases no longer receive security updates. Windows manages .NET Framework 3.5 separately.
- **Language** — Click **RU** or **EN** beside the version at the bottom of the sidebar. Your selection stays in place.

## Build and contribute

Slate uses C++20, Win32 and GDI+. With PowerShell and MinGW-w64 UCRT64 on your PATH, run the following from the repository root.

```powershell
.\build.ps1
.\check.ps1
```

The portable build is written to `dist\Slate.exe`. The UI checks use a mock installer. See [the contributor guide](CONTRIBUTING.md) for catalog edits, localization and network tests.

[Request an app](https://github.com/scurpose/Slate/issues/new?template=app-request.yml) · [Report a bug](https://github.com/scurpose/Slate/issues/new?template=bug-report.yml) · [Third-party notices](docs/NOTICES.md)
