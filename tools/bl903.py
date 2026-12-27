#!/usr/bin/env python3
"""Build, test and run BL-903-16B apps from any directory in the repo.

Usage:
    bl903 build [app]             Build app.dfxz (or all apps from repo root)
    bl903 run [app] [-- args...]  Build and run app against desktop libsdl2
    bl903 test                    Build and run host SDL2 shim unit tests
    bl903 clean                   Remove build/

When invoked inside src/apps/<name>/ (or a subdirectory of it), <name> is
inferred automatically if omitted.
"""

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path


def repo_root() -> Path:
    return Path(__file__).resolve().parent.parent


def list_apps(root: Path) -> list[str]:
    apps_dir = root / "src" / "apps"
    if not apps_dir.is_dir():
        return []
    return sorted(
        entry.name
        for entry in apps_dir.iterdir()
        if entry.is_dir() and (entry / "CMakeLists.txt").is_file()
    )


def detect_app(root: Path, cwd: Path) -> str | None:
    apps_dir = (root / "src" / "apps").resolve()
    try:
        rel = cwd.resolve().relative_to(apps_dir)
    except ValueError:
        return None
    if not rel.parts:
        return None
    candidate = rel.parts[0]
    return candidate if (apps_dir / candidate / "CMakeLists.txt").is_file() else None


def resolve_app(root: Path, cwd: Path, explicit: str | None, *, required: bool) -> str | None:
    apps = list_apps(root)
    name = explicit if explicit is not None else detect_app(root, cwd)
    if name is None:
        if required:
            avail = ", ".join(apps) if apps else "(none)"
            raise ValueError(f"no app specified and cwd is not inside src/apps/<name>; available: {avail}")
        return None
    if name not in apps:
        avail = ", ".join(apps) if apps else "(none)"
        raise ValueError(f"unknown app '{name}'; available: {avail}")
    return name


def _preset_configured(root: Path, preset: str) -> bool:
    return (root / "build" / preset / "CMakeCache.txt").is_file()


def plan_commands(
    root: Path,
    command: str,
    app: str | None = None,
    extra_args: list[str] | None = None,
) -> tuple[list[list[str]], list[str] | None]:
    """Return (root_commands, exec_cmd_in_cwd) for a subcommand."""
    cmds: list[list[str]] = []
    if command == "build":
        if not _preset_configured(root, "txw818"):
            cmds.append(["cmake", "--preset", "txw818"])
        build_cmd = ["cmake", "--build", "--preset", "txw818"]
        if app:
            build_cmd += ["--target", f"{app}_dfxz"]
        cmds.append(build_cmd)
        return cmds, None

    if command == "run":
        if not app:
            raise ValueError("run requires an app name")
        if not _preset_configured(root, "host-sdl2"):
            cmds.append(["cmake", "--preset", "host-sdl2"])
        cmds.append(["cmake", "--build", "--preset", "host-sdl2", "--target", app])
        binary = str(root / "build" / "host-sdl2" / "bin" / app)
        return cmds, [binary, *(extra_args or [])]

    if command == "test":
        if not _preset_configured(root, "test"):
            cmds.append(["cmake", "--preset", "test"])
        cmds.append(["cmake", "--build", "--preset", "test"])
        cmds.append(["ctest", "--preset", "test", "--output-on-failure"])
        return cmds, None

    raise ValueError(f"unsupported command: {command}")


def _parse_args(argv: list[str]) -> tuple[argparse.Namespace, list[str]]:
    if "--" in argv:
        sep = argv.index("--")
        head, tail = argv[:sep], argv[sep + 1 :]
    else:
        head, tail = argv, []

    parser = argparse.ArgumentParser(prog="bl903", description=__doc__.splitlines()[0])
    sub = parser.add_subparsers(dest="command", required=True)

    p_build = sub.add_parser("build", help="build TXW818 .dfxz target(s)")
    p_build.add_argument("app", nargs="?", help="app under src/apps/ (default: cwd or all)")

    p_run = sub.add_parser("run", help="build and run app on desktop SDL2")
    p_run.add_argument("app", nargs="?", help="app under src/apps/ (default: cwd)")

    sub.add_parser("test", help="build and run host SDL2 shim unit tests")
    sub.add_parser("clean", help="remove build/ directory")

    args = parser.parse_args(head)
    if tail and args.command != "run":
        parser.error("extra arguments after '--' are only supported for 'run'")
    return args, tail


def main(argv: list[str] | None = None) -> int:
    args, extra_args = _parse_args(sys.argv[1:] if argv is None else argv)
    root = repo_root()
    cwd = Path.cwd()

    if args.command == "clean":
        build_dir = root / "build"
        if build_dir.exists():
            shutil.rmtree(build_dir)
        return 0

    try:
        app = None
        if args.command in ("build", "run"):
            app = resolve_app(root, cwd, args.app, required=(args.command == "run"))
        root_cmds, exec_cmd = plan_commands(root, args.command, app, extra_args)
    except ValueError as error:
        print(f"bl903: {error}", file=sys.stderr)
        return 2

    for cmd in root_cmds:
        result = subprocess.run(cmd, cwd=root, check=False)
        if result.returncode != 0:
            return result.returncode

    if exec_cmd is not None:
        os.execvp(exec_cmd[0], exec_cmd)
    return 0


if __name__ == "__main__":
    sys.exit(main())
