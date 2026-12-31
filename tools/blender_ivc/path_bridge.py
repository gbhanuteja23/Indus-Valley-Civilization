"""WSL2 <-> Windows Blender MCP path translation & staging bridge.

Ensures Windows Blender (`bpy`) never receives POSIX `/mnt/<drive>/...` paths,
and provides an automatic `D:\\1-Projects\\.ivc_usd_staging` fallback if a path
ever sits on a `\\\\wsl.localhost\\...` UNC share.
"""

from __future__ import annotations

import os
from pathlib import Path, PurePosixPath, PureWindowsPath
import re
import shutil
import subprocess

_MNT_DRIVE_RE = re.compile(r"^/mnt/([a-zA-Z])(?:/(.*))?$")
_WIN_DRIVE_RE = re.compile(r"^([a-zA-Z]):[\\/](.*)$")

DEFAULT_WSL_STAGING = Path("/mnt/d/1-Projects/.ivc_usd_staging")
DEFAULT_WIN_STAGING = "D:\\1-Projects\\.ivc_usd_staging"


def wsl_to_windows(path: str | os.PathLike[str], resolve: bool = True) -> str:
    """Translate a WSL path (`/mnt/d/...`) to a native Windows path (`D:\\...`)."""
    raw = str(path)
    if _WIN_DRIVE_RE.match(raw):
        return str(PureWindowsPath(raw))

    if resolve and not raw.startswith("\\\\"):
        p = Path(raw)
        try:
            raw = str(p.resolve())
        except OSError:
            raw = os.path.abspath(raw)

    m = _MNT_DRIVE_RE.match(raw)
    if m:
        drive = m.group(1).upper()
        rest = m.group(2) or ""
        win_rest = rest.replace("/", "\\")
        return f"{drive}:\\{win_rest}" if win_rest else f"{drive}:\\"

    wslpath_bin = shutil.which("wslpath") or "/usr/bin/wslpath"
    if os.path.exists(wslpath_bin):
        res = subprocess.run(
            [wslpath_bin, "-w", raw],
            check=True,
            capture_output=True,
            text=True,
        )
        return res.stdout.strip()

    raise ValueError(f"Cannot translate non-/mnt/ WSL path without wslpath: {raw}")


def windows_to_wsl(win_path: str) -> Path:
    """Translate a Windows drive path (`D:\\...`) to a WSL `/mnt/<drive>/...` Path."""
    m = _WIN_DRIVE_RE.match(win_path)
    if m:
        drive = m.group(1).lower()
        rest = m.group(2).replace("\\", "/")
        return Path(PurePosixPath(f"/mnt/{drive}/{rest}"))
    return Path(win_path)


def is_unc_windows_path(win_path: str) -> bool:
    return win_path.startswith("\\\\")


def resolve_usd_export_target(wsl_dest: str | os.PathLike[str]) -> tuple[str, Path | None]:
    """Return `(windows_export_path, staging_wsl_path_if_unc)`.

    If `wsl_dest` translates to a direct drive path (`D:\\...`), returns `(win_path, None)`.
    If it translates to a UNC path (`\\\\wsl.localhost\\...`), returns a staging path under
    `D:\\1-Projects\\.ivc_usd_staging` and its WSL Path so the caller can move it after export.
    """
    dest = Path(wsl_dest).resolve()
    dest.parent.mkdir(parents=True, exist_ok=True)
    win_path = wsl_to_windows(dest, resolve=False)
    if not is_unc_windows_path(win_path):
        return win_path, None

    DEFAULT_WSL_STAGING.mkdir(parents=True, exist_ok=True)
    staged_wsl = DEFAULT_WSL_STAGING / dest.name
    staged_win = f"{DEFAULT_WIN_STAGING}\\{dest.name}"
    return staged_win, staged_wsl


def finalize_staged_export(staged_wsl: Path | None, final_wsl_dest: str | os.PathLike[str]) -> Path:
    """Move a staged USD export into `final_wsl_dest` if UNC staging was used."""
    final_path = Path(final_wsl_dest).resolve()
    if staged_wsl is not None and staged_wsl.exists():
        final_path.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(staged_wsl), str(final_path))
    return final_path


if __name__ == "__main__":
    cwd = Path.cwd()
    print(f"WSL CWD    : {cwd}")
    print(f"Windows CWD: {wsl_to_windows(cwd)}")
