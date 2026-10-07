"""Run the Bottles WineDBG GDB proxy for an already running speed.exe."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


def main():
    bottles = Path.home() / ".var/app/com.usebottles.bottles/data/bottles"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", type=Path,
                        default=bottles / "bottles/Endless-Space")
    parser.add_argument("--wine", type=Path,
                        default=bottles / "runners/soda-11.0-5/bin/wine")
    parser.add_argument("--pid", default="auto",
                        help="Wine Windows PID in hex, or auto (never Linux PID)")
    parser.add_argument("--port", type=int, default=31337)
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--flatpak-instance", default="auto",
                        help="Bottles Flatpak instance ID, auto, or none for host Wine")
    args = parser.parse_args()
    if not args.wine.is_file() or not (args.prefix / "system.reg").is_file():
        parser.error("Wine runner or initialized prefix missing; set --wine/--prefix")
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535")

    env = os.environ.copy()
    env.update(WINEPREFIX=str(args.prefix.resolve()), WINEDEBUG="-all")
    # Use the 32-bit debugger even in the win64 Bottles prefix.
    command = [str(args.wine), "C:\\windows\\syswow64\\winedbg.exe"]
    instance = args.flatpak_instance
    flatpak = shutil.which("flatpak")
    if instance == "auto":
        instances = []
        if flatpak:
            result = subprocess.run([flatpak, "ps", "--columns=instance,application"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                    text=True, timeout=10, check=True)
            instances = [fields[0] for line in result.stdout.splitlines()
                         if len(fields := line.split()) == 2
                         and fields[1] == "com.usebottles.bottles"]
        if len(instances) > 1:
            parser.error("Multiple Bottles sandboxes; specify --flatpak-instance")
        instance = instances[0] if instances else "none"
    if instance != "none":
        if not flatpak:
            parser.error("flatpak is required for --flatpak-instance")
        # The host and Flatpak have different /tmp Wine server sockets, even
        # when WINEPREFIX points to the same directory. Join the running sandbox.
        command = [flatpak, "enter", instance, "/usr/bin/env",
                   f"WINEPREFIX={env['WINEPREFIX']}", "WINEDEBUG=-all"] + command
        print(f"[CPA] WineDBG inside Bottles Flatpak instance {instance}", flush=True)
    if args.list or args.pid == "auto":
        result = subprocess.run(command + ["--command", "info proc"], env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, timeout=30, check=True)
        if args.list:
            print(result.stdout, end="")
            return
        pids = re.findall(r"^\s*([0-9a-fA-F]{8})\s+\d+\s+.*'speed\.exe'\s*$",
                          result.stdout, re.MULTILINE | re.IGNORECASE)
        if len(pids) != 1:
            parser.error("Expected one running speed.exe in this prefix. Start the game "
                         "in Bottles, or use --list and specify --pid.\n" + result.stdout)
        args.pid = pids[0]
    if not re.fullmatch(r"(?:0[xX])?[0-9a-fA-F]+", args.pid):
        parser.error("--pid must be a Wine Windows PID in hex, or auto")
    pid = int(args.pid, 16)
    if not 0 < pid <= 0xFFFFFFFF:
        parser.error("--pid is outside the Windows PID range")
    print(f"[CPA] Attaching WineDBG to Windows PID 0x{pid:08x}", flush=True)
    # exec lets VS Code manage the proxy lifetime directly.
    os.execvpe(command[0], command + ["--gdb", "--no-start", "--port",
                                   str(args.port), str(pid)], env)


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError) as error:
        print(f"[CPA] WineDBG failed: {error}", file=sys.stderr)
        sys.exit(1)
