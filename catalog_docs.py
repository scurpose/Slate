"""Generate the searchable GitHub catalog from the same data as the Windows app."""

import re
from collections import defaultdict
from pathlib import Path


def category_link(title):
    # GitHub removes punctuation before changing spaces to dashes.
    anchor = re.sub(r"[^\w -]", "", title.lower()).replace(" ", "-")
    return f"[{title}](#{anchor})"


def source_label(package):
    if package.startswith("gh:"):
        owner, name, _ = package[3:].split("/")
        return f"[GitHub release](https://github.com/{owner}/{name}/releases/latest)"
    if package.startswith("store:"):
        return f"[Microsoft Store](https://apps.microsoft.com/detail/{package[6:]})"
    if package.startswith("url:"):
        return f"File from `{package.split('/')[2]}`"
    if package.startswith("web:"):
        return f"[Website]({package[4:]})"
    package_id, _, arch = package.partition("@")
    suffix = f" ({arch})" if arch else ""
    return f"WinGet · `{package_id}`{suffix}"


groups = defaultdict(list)
category = None
for line in Path("catalog.txt").read_text(encoding="utf-8-sig").splitlines():
    if line.startswith("[") and line.endswith("]"):
        category = line[1:-1]
    elif "|" in line and not line.startswith("#"):
        name, package, description, icon = line.lstrip("*").split("|")
        if package.startswith("local:"):
            continue
        if not category or not (Path("icons") / f"{icon}.png").is_file():
            raise ValueError(f"Missing category or icon for {name}")
        groups[category].append((name, description, source_label(package)))

entry_count = sum(len(entries) for entries in groups.values())
out = [
    "# Slate app catalog",
    "",
    f"**{entry_count} entries in {len(groups)} categories.** Use your browser’s Find command to look up an app. "
    "Separate runtime versions and architectures have their own rows.",
    "",
    "[Download Slate.exe](https://github.com/scurpose/Slate/releases/latest/download/Slate.exe) · "
    "[How to install](../README.md#set-up-a-fresh-pc) · "
    "[Request an app](https://github.com/scurpose/Slate/issues/new?template=app-request.yml)",
    "",
    "WinGet and Microsoft Store entries use the install queue. Files require a manual launch or extraction. "
    "Website entries open a setup or licensing page. Availability can vary by region and Windows version.",
    "",
    " · ".join(category_link(title) for title in groups),
    "",
]
for title, entries in groups.items():
    out.extend([f"## {title}", "", "| App | Purpose | Source |", "| --- | --- | --- |"])
    for name, description, source in entries:
        out.append(f"| {name} | {description} | {source} |")
    out.append("")
Path("docs").mkdir(exist_ok=True)
Path("docs/CATALOG.md").write_text("\n".join(out), encoding="utf-8")
print(f"Generated {entry_count} entries across {len(groups)} categories.")
