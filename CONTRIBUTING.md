# Contributing to Slate

For a new app, [send its name and official source](https://github.com/scurpose/Slate/issues/new?template=app-request.yml). For a bug, [share the steps to reproduce it](https://github.com/scurpose/Slate/issues/new?template=bug-report.yml). Remove account names, file paths and private data from logs or screenshots.

## Build on Windows

Use PowerShell with a MinGW-w64 UCRT64 toolchain. Both `g++` and `windres` must be on PATH. A normal build uses the included artwork and data, with no Python or network access required.

| Command | Result |
| --- | --- |
| `.\build.ps1` | Compile and copy the portable build to `dist\Slate.exe`. |
| `.\build.ps1 -Stage` | Compile into `build` without replacing the local release file. |
| `.\check.ps1` | After building, run the hidden UI tests with a mock installer and sample inventory. |
| `.\build.ps1 -Stage -Test` | Check package metadata and download sample archives without installing them. Requires internet and WinGet. |
| `python catalog_docs.py` | Regenerate the GitHub app list, the website catalog and its icons. |

## Add a catalog entry

Choose an existing category in [catalog.txt](catalog.txt). Each line has four fields separated by a vertical bar. For example, the Firefox record is shown below.

```text
*Firefox|Mozilla.Firefox|Mozilla web browser|firefox.com
```

The fields are the display name, source, short English description and icon filename without the extension. A leading asterisk includes the app in **Essentials**.

| Source format | Behavior |
| --- | --- |
| `Publisher.Package` | Install by exact WinGet ID. Check the publisher with `winget show --id Publisher.Package --exact --source winget`. |
| `store:PRODUCT_ID` | Install from Microsoft Store through WinGet. |
| `gh:owner/repo/asset-pattern` | Save one matching file from the latest GitHub release. Use at most one wildcard. |
| `url:https://…` | Save a file from the publisher over HTTPS. |
| `web:https://…` | Open a page for a manual setup step. |

1. Use a stable, official source. Choose the correct Windows architecture. Avoid repacks and third-party installer mirrors.
2. Add a PNG under `icons/` and document attribution as needed. Include a disk estimate in MiB in `estimates.txt` using the same source identifier. Use zero for a website.
3. If necessary, add executable paths, registry display names or an AppX identity in `detection.txt`. Verify the match against the main product and any similarly named components.
4. Add Russian translations under `locales/ru.inc` when the name or description is new. Keep the English name as the lookup key.
5. Update the catalog counts and tests, regenerate [the catalog](docs/CATALOG.md), then build and run the checks above.

## Preview the website

GitHub Pages serves `docs/` from the `main` branch. Run `python catalog_docs.py` after editing the catalog, estimates or app icons. The generator skips local folder entries. Commit the generated files with your changes.

Run `python -m http.server 8000 --bind 127.0.0.1 --directory docs` from the repository root, then open [the local site](http://127.0.0.1:8000/). Check search, category filters and the downloaded list. Open the list in Slate with **Ctrl+O** and verify the selection before installing anything.

For a new release, update the version and catalog totals in `docs/index.html`. The download button follows the latest release as long as the Windows asset is named `Slate.exe`.

## Repository layout

The Win32 UI lives in `main.cpp`, `controls.hpp` and `libraries.hpp`. The queue uses `workflow.hpp` and `events.hpp`. See `inventory.hpp` for detection, `engine.hpp` and `actions.hpp` for package operations, and `bootstrap.ps1` for WinGet initialization. `version.rc` supplies the version shown in the sidebar and file properties.

Keep private profiles, installers and machine-generated logs out of pull requests.
