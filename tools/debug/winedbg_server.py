"""Run the Bottles WineDBG GDB proxy, optionally launching the game first."""

import argparse
import configparser
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time


def bottles_instance(flatpak, parser):
    instances = []
    if flatpak:
        result = subprocess.run([flatpak, "ps", "--columns=instance,application"],
                                capture_output=True, text=True, timeout=10, check=True)
        instances = [fields[0] for line in result.stdout.splitlines()
                     if len(fields := line.split()) == 2
                     and fields[1] == "com.usebottles.bottles"]
    if len(instances) > 1:
        parser.error("Multiple Bottles sandboxes; specify --flatpak-instance")
    return instances[0] if instances else "none"


def game_processes(executable):
    processes = []
    for process in Path("/proc").glob("[0-9]*"):
        try:
            # Only inspect Wine game processes, not every process's mappings.
            if b"speed.exe" not in (process / "cmdline").read_bytes().lower():
                continue
            mappings = (process / "maps").read_text().lower()
        except (OSError, UnicodeError):
            continue
        if str(executable).lower() in mappings:
            processes.append((process, mappings))
    return processes


def launch_game(args, flatpak, parser):
    executable = (args.prefix / "drive_c/Games/Need for Speed - Most Wanted/speed.exe").resolve()
    asi = executable.parent / "SCRIPTS/CopPlayerAlly.asi"
    if not executable.is_file() or not asi.is_file():
        parser.error("Installed speed.exe or SCRIPTS/CopPlayerAlly.asi missing")
    if game_processes(executable):
        parser.error("speed.exe is already running; use the Attach configuration")
    command = [flatpak, "run", "--command=bottles-cli", "com.usebottles.bottles",
               "run", "-b", args.bottle, "-e", str(executable)]
    print(f"[CPA] Starting {executable.name} in Bottles ({args.bottle})", flush=True)
    launcher = subprocess.Popen(command)
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline:
        mappings = game_processes(executable)
        if len(mappings) > 1:
            parser.error("Multiple speed.exe processes; use the Attach configuration")
        if mappings and str(asi).lower() in mappings[0][1]:
            # The CLI can create a sandbox separate from the Bottles UI.
            # Attach inside the game's sandbox, not an arbitrary running instance.
            info = configparser.ConfigParser(interpolation=None)
            info.read_string((mappings[0][0] / "root/.flatpak-info").read_text())
            if info.get("Application", "name", fallback="") != "com.usebottles.bottles":
                parser.error("speed.exe is not running inside Bottles")
            return info.get("Instance", "instance-id")
        if launcher.poll() not in (None, 0):
            parser.error(f"Bottles launcher failed with exit code {launcher.returncode}")
        time.sleep(0.5)
    parser.error("Timed out waiting for speed.exe to load CopPlayerAlly.asi")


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
    parser.add_argument("--launch", action="store_true",
                        help="Start the Bottles program and wait for the ASI before attaching")
    parser.add_argument("--bottle", default="Games")
    parser.add_argument("--flatpak-instance", default="auto",
                        help="Bottles Flatpak instance ID, auto, or none for host Wine")
    args = parser.parse_args()
    if not args.wine.is_file() or not (args.prefix / "system.reg").is_file():
        parser.error("Wine runner or initialized prefix missing; set --wine/--prefix")
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535")
    if args.launch and (args.list or args.pid != "auto" or args.flatpak_instance == "none"):
        parser.error("--launch requires automatic PID discovery inside Bottles")

    env = os.environ.copy()
    env.update(WINEPREFIX=str(args.prefix.resolve()), WINEDEBUG="-all")
    # Use the 32-bit debugger even in the win64 Bottles prefix.
    command = [str(args.wine), "C:\\windows\\syswow64\\winedbg.exe"]
    instance = args.flatpak_instance
    flatpak = shutil.which("flatpak")
    if args.launch:
        if not flatpak:
            parser.error("flatpak is required for --launch")
        instance = launch_game(args, flatpak, parser)
    elif instance == "auto":
        instance = bottles_instance(flatpak, parser)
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
    except (OSError, subprocess.SubprocessError, configparser.Error) as error:
        print(f"[CPA] WineDBG failed: {error}", file=sys.stderr)
        sys.exit(1)
