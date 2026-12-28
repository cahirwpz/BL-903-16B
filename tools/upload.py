"""Run a debug build from the console's RAM over a CK-Link probe.

`bl903 upload` calls upload(). It starts T-Head DebugServer, retries until the
console answers, and lets GDB run tools/ram-run.gdb. It writes no flash.

Stock apps soon take over the JTAG pin PA10, so the probe can attach only
shortly after power-on. Hence the retries, and the timeout when the menu's
entry breakpoint never triggers. See docs/probe.md.
"""

import os
import pty
import select
import signal
import subprocess
import tempfile
import threading
import time
from pathlib import Path

PORT = 1025
SERVER = ".venv/debugserver/csky-debugserver"
SERVER_ARGS = ["-setcdi", "2", "-port", str(PORT), "-skip-enter"]
# DebugServer's limits, in kHz. The default is a safe speed for a first attach.
CLOCK_MIN, CLOCK_MAX, CLOCK_DEFAULT = 100, 24000, 120
GDB = ".venv/csky-elfabiv2/bin/csky-elfabiv2-gdb"
SCRIPT = "tools/ram-run.gdb"

# Printed by DebugServer once it has a target, and when it has no probe.
READY = "target remote"
NO_PROBE = "No T-HEAD CKLINK"
# Printed by SCRIPT at the menu's entry and once the program has read back
# correctly; and its exit code for a bad record.
AT_ENTRY = "ram-run: board ID"
VERIFIED = "ram-run: verified"
BAD_RECORD = 3


class UploadError(Exception):
    pass


class Server:
    """DebugServer on a pseudo-terminal, so its output is not held back."""

    def __init__(self, command: list[str]):
        self.output = ""
        self.fd, child = pty.openpty()
        self.process = subprocess.Popen(
            command, stdin=child, stdout=child, stderr=child, start_new_session=True
        )
        os.close(child)

    def wait_ready(self, timeout: float) -> bool:
        """Wait for a target; False if the server gave up or took too long."""
        deadline = time.monotonic() + timeout
        while READY not in self.output:
            left = deadline - time.monotonic()
            if left <= 0 or not select.select([self.fd], [], [], left)[0]:
                return False
            try:
                data = os.read(self.fd, 4096)
            except OSError:  # the server exited
                return False
            self.output += data.decode("utf-8", "replace")
        # Keep reading, or a full terminal buffer would block the server.
        threading.Thread(target=self._drain, daemon=True).start()
        return True

    def _drain(self) -> None:
        try:
            while os.read(self.fd, 4096):
                pass
        except OSError:
            pass

    def stop(self) -> None:
        self.process.terminate()
        try:
            self.process.wait(2)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()


def run_batch(command: list[str], entry_timeout: float) -> tuple[bool, bool, int]:
    """Run GDB, echoing its output. Return (reached the entry, verified, exit code)."""
    gdb = subprocess.Popen(
        command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True
    )
    timer = threading.Timer(entry_timeout, gdb.kill)
    timer.start()
    at_entry = verified = False
    try:
        for line in gdb.stdout:
            if AT_ENTRY in line:
                timer.cancel()
                at_entry = True
            verified = verified or VERIFIED in line
            print(line, end="", flush=True)
        return at_entry, verified, gdb.wait()
    finally:
        timer.cancel()
        gdb.kill()
        gdb.wait()
        gdb.stdout.close()


def run_interactive(command: list[str]) -> int:
    """Hand the terminal to GDB; Ctrl-C must interrupt the app, not us."""
    previous = signal.signal(signal.SIGINT, signal.SIG_IGN)
    try:
        return subprocess.run(
            command, check=False, preexec_fn=lambda: signal.signal(signal.SIGINT, signal.SIG_DFL)
        ).returncode
    finally:
        signal.signal(signal.SIGINT, previous)


def upload(
    root: Path,
    elf: Path,
    *,
    interactive: bool = False,
    clock: int = CLOCK_DEFAULT,
    attach_timeout: float = 60,
    ready_timeout: float = 10,
    entry_timeout: float = 20,
) -> None:
    """Load elf and leave it running, or stop at main() in GDB. clock is in kHz."""
    if not CLOCK_MIN <= clock <= CLOCK_MAX:
        raise UploadError(f"clock must be {CLOCK_MIN} to {CLOCK_MAX} kHz, not {clock}")
    server_path = root / SERVER
    if not server_path.is_file():
        raise UploadError("DebugServer is missing; run: make -s -f setup/Makefile debugserver")
    with tempfile.TemporaryDirectory(prefix="bl903-upload-") as scratch:
        # SCRIPT writes its scratch files to GDB's current directory.
        gdb = [str(root / GDB), "-q", "-ex", f"cd {scratch}", "-x", str(root / SCRIPT), "-ex", f"cd {Path.cwd()}"]
        if interactive:
            gdb += ["-ex", "tbreak main", "-ex", "continue", str(elf)]
        else:
            gdb += ["-batch", "-ex", "detach", str(elf)]
        server = [str(server_path), "-setclk", f"{clock}k", *SERVER_ARGS]
        _attach_and_run(server, gdb, interactive, clock, attach_timeout, ready_timeout, entry_timeout)


def _attach_and_run(
    server_command: list[str],
    gdb: list[str],
    interactive: bool,
    clock: int,
    attach_timeout: float,
    ready_timeout: float,
    entry_timeout: float,
) -> None:
    print("upload: switch the console off and on now; waiting for it...", flush=True)
    deadline = time.monotonic() + attach_timeout
    while time.monotonic() < deadline:
        server = Server(server_command)
        try:
            if not server.wait_ready(ready_timeout):
                if NO_PROBE in server.output:
                    raise UploadError("no CK-Link probe found; check USB and the udev rule (docs/probe.md)")
                time.sleep(0.1)
                continue
            if interactive:
                if run_interactive(gdb) == BAD_RECORD:
                    raise UploadError("no valid board record at the menu's entry")
                return
            at_entry, verified, code = run_batch(gdb, entry_timeout)
            if at_entry and verified and code == 0:
                print(f"upload: running, loaded at {clock} kHz. Power-cycle to return to the menu.")
                return
            if at_entry and not verified:
                raise UploadError(f"the app was not loaded correctly at {clock} kHz; try a lower --clock")
            if at_entry:
                raise UploadError(f"GDB failed after attaching (exit code {code})")
            if code == BAD_RECORD:
                raise UploadError("no valid board record at the menu's entry")
            print("upload: missed the menu's start; switch the console off and on again.", flush=True)
        finally:
            server.stop()
            os.close(server.fd)
    hint = "try a lower --clock" if clock > CLOCK_DEFAULT else "see docs/probe.md"
    raise UploadError(f"the console did not answer within {attach_timeout:g} s; {hint}")
