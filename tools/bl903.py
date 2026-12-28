#!/usr/bin/env python3
"""Build, test and run BL-903-16B apps from any directory in the repo.

Usage:
    bl903 build [app]             Build app.dfxz (or all apps from repo root)
    bl903 build --debug [app]     Same for GDB over JTAG, in build/txw818-debug
    bl903 upload [app]            Build for debug and run it from the console's RAM
    bl903 upload --gdb [app]      Same, but stop at main() in GDB
    bl903 upload --clock KHZ [app]  Same, at another JTAG clock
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

import upload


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
    *,
    debug: bool = False,
) -> tuple[list[list[str]], list[str] | None]:
    """Return (root_commands, exec_cmd_in_cwd) for a subcommand."""
    cmds: list[list[str]] = []
    if command == "build":
        preset = "txw818-debug" if debug else "txw818"
        if not _preset_configured(root, preset):
            cmds.append(["cmake", "--preset", preset])
        build_cmd = ["cmake", "--build", "--preset", preset]
        if app:
            build_cmd += ["--target", f"{app}_dfxz"]
        cmds.append(build_cmd)
        return cmds, None

    if command == "upload":
        if not app:
            raise ValueError("upload requires an app name")
        return plan_commands(root, "build", app, debug=True)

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

    p_build.add_argument("--debug", action="store_true", help="keep JTAG pins and add debug info")

    p_run = sub.add_parser("run", help="build and run app on desktop SDL2")
    p_run.add_argument("app", nargs="?", help="app under src/apps/ (default: cwd)")

    p_upload = sub.add_parser("upload", help="run app from the console's RAM over CK-Link")
    p_upload.add_argument("app", nargs="?", help="app under src/apps/ (default: cwd)")
    p_upload.add_argument("--gdb", action="store_true", help="stop at main() and stay in GDB")
    p_upload.add_argument(
        "--clock",
        type=int,
        default=upload.CLOCK_DEFAULT,
        metavar="KHZ",
        help=f"JTAG clock, {upload.CLOCK_MIN} to {upload.CLOCK_MAX} kHz (default: {upload.CLOCK_DEFAULT})",
    )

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
        if args.command in ("build", "run", "upload"):
            app = resolve_app(root, cwd, args.app, required=(args.command != "build"))
        root_cmds, exec_cmd = plan_commands(
            root, args.command, app, extra_args, debug=getattr(args, "debug", False)
        )
    except ValueError as error:
        print(f"bl903: {error}", file=sys.stderr)
        return 2

    for cmd in root_cmds:
        result = subprocess.run(cmd, cwd=root, check=False)
        if result.returncode != 0:
            return result.returncode

    if args.command == "upload":
        try:
            elf = root / "build" / "txw818-debug" / f"{app}.elf"
            upload.upload(root, elf, interactive=args.gdb, clock=args.clock)
        except upload.UploadError as error:
            print(f"bl903: {error}", file=sys.stderr)
            return 1
        except KeyboardInterrupt:
            return 130
        return 0

    if exec_cmd is not None:
        os.execvp(exec_cmd[0], exec_cmd)
    return 0


if __name__ == "__main__":
    sys.exit(main())
