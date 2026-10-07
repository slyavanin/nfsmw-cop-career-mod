"""Load matching MinGW ASI symbols when Rider attaches to the Wine game."""

import hashlib
from pathlib import Path
import re
import signal
import struct

import lldb


ROOT = Path(__file__).resolve().parents[2]
SYMBOLS = ROOT / "build/mingw-debug/CopPlayerAlly.asi"


def mapped_asi(pid):
    """Find the PE header mapping, not the executable .text mapping."""
    for line in Path(f"/proc/{pid}/maps").read_text().splitlines():
        fields = line.split(maxsplit=5)
        if len(fields) != 6 or int(fields[2], 16) != 0:
            continue
        path = re.sub(r"\\([0-7]{3})", lambda m: chr(int(m[1], 8)), fields[5])
        if Path(path).name.lower() == "copplayerally.asi":
            return int(fields[0].split("-")[0], 16), Path(path)
    return None


def pe_info(data):
    if data[:2] != b"MZ":
        raise ValueError("ASI has no MZ header")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("ASI has no PE header")
    if struct.unpack_from("<H", data, pe + 24)[0] != 0x10B:
        raise ValueError("Expected a PE32 ASI")
    count = struct.unpack_from("<H", data, pe + 6)[0]
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    section_table = pe + 24 + optional_size
    # Long PE/COFF section names (e.g. .debug_info) use the COFF string table.
    symbol_table, symbol_count = struct.unpack_from("<II", data, pe + 12)
    strings = symbol_table + symbol_count * 18
    names = []
    for i in range(count):
        name = data[section_table + i * 40:section_table + i * 40 + 8].rstrip(b"\0")
        if name.startswith(b"/"):
            start = strings + int(name[1:])
            name = data[start:data.index(b"\0", start)]
        names.append(name)
    return struct.unpack_from("<I", data, pe + 52)[0], names


def load_symbols(target):
    process = target.GetProcess()
    if not process.IsValid() or process.GetState() != lldb.eStateStopped:
        return None
    mapping = mapped_asi(process.GetProcessID())
    if mapping is None:
        return None
    base, installed = mapping
    installed_data = installed.read_bytes()
    # An installed Debug ASI already contains the correct symbols.
    preferred, sections = pe_info(installed_data)
    symbols = installed
    if b".debug_info" not in sections:
        if not SYMBOLS.is_file():
            raise ValueError(f"Debug ASI is missing: {SYMBOLS}")
        debug_data = SYMBOLS.read_bytes()
        if hashlib.sha256(debug_data).digest() != hashlib.sha256(installed_data).digest():
            raise ValueError("Installed ASI differs from build/mingw-debug/CopPlayerAlly.asi. "
                             "Install the Debug ASI and restart speed.exe.")
        preferred, sections = pe_info(debug_data)
        symbols = SYMBOLS
    if b".debug_info" not in sections:
        raise ValueError(f"ASI contains no DWARF debug information: {symbols}")
    error = lldb.SBError()
    pe = struct.unpack_from("<I", installed_data, 0x3C)[0]
    header_size = struct.unpack_from("<I", installed_data, pe + 84)[0]
    if not 0 < header_size <= len(installed_data):
        raise ValueError("Invalid PE header size")
    header = process.ReadMemory(base, header_size, error)
    if error.Fail():
        raise ValueError(f"LLDB cannot read ASI header at 0x{base:08x}: {error.GetCString()}")
    if len(header) != header_size:
        raise ValueError(f"LLDB read only {len(header)} of {header_size} ASI header bytes")
    # Wine's map_image updates OptionalHeader.ImageBase during ASLR relocation.
    # Compare the remaining header bytes, retaining the on-disk preferred base
    # for SetModuleLoadAddress below.
    normalized = bytearray(header)
    normalized[pe + 52:pe + 56] = installed_data[pe + 52:pe + 56]
    if normalized != installed_data[:header_size]:
        offsets = [f"0x{i:x}" for i, (disk, memory) in enumerate(
            zip(installed_data[:header_size], normalized)) if disk != memory]
        raise ValueError("Mapped ASI header differs from the file on disk outside ImageBase "
                         f"(offsets: {', '.join(offsets[:8])}); restart speed.exe.")
    file_spec = lldb.SBFileSpec(str(symbols))
    module = target.FindModule(file_spec)
    if not module.IsValid():
        module = target.AddModule(str(symbols), "i386-pc-windows", None)
    if not module.IsValid():
        raise ValueError(f"LLDB cannot read the ASI module: {symbols}")
    # SBTarget takes uint64_t, including when relocation moves the image down.
    error = target.SetModuleLoadAddress(module, (base - preferred) & 0xFFFFFFFFFFFFFFFF)
    if error.Fail():
        raise ValueError(error.GetCString())
    if module.FindFunctions("cpa::nfs::InstallInputHooks").GetSize() == 0:
        raise ValueError("LLDB loaded the module but cannot resolve InstallInputHooks")
    return f"[CPA] ASI symbols loaded: {symbols}; base=0x{base:08x}"


class AsiSymbolsHook:
    def __init__(self, target, extra_args, internal_dict):
        self.loaded_pid = None
        self.last_error = None
        self.first_stop = None
        self.continue_attach = False

    def handle_stop(self, exe_ctx, stream):
        process = exe_ctx.GetProcess()
        stop = (process.GetProcessID(), process.GetStopID())
        if self.first_stop is None or self.first_stop[0] != stop[0]:
            self.first_stop = stop
            # Attach can stop every Wine thread with SIGSTOP. Resume only this
            # initial technical stop; a breakpoint, step or other signal wins.
            self.continue_attach = True
            for thread in process:
                reason = thread.GetStopReason()
                if reason in (lldb.eStopReasonInvalid, lldb.eStopReasonNone):
                    continue
                if (reason == lldb.eStopReasonSignal
                        and thread.GetStopReasonDataAtIndex(0) == signal.SIGSTOP):
                    continue
                self.continue_attach = False
                break
            if self.continue_attach:
                stream.Print("[CPA] Continuing initial attach stop after loading symbols.\n")
        # LLDB asks the hook once per stopped thread. Every callback for the
        # initial stop must vote to continue, including after symbols are loaded.
        should_stop = not (self.continue_attach and stop == self.first_stop)
        if process.GetProcessID() == self.loaded_pid:
            return should_stop
        try:
            message = load_symbols(exe_ctx.GetTarget())
            if message:
                self.loaded_pid = process.GetProcessID()
                stream.Print(message + "\n")
        except (OSError, ValueError, struct.error) as error:
            message = str(error)
            if message != self.last_error:
                stream.Print(f"[CPA] {message}\n")
                self.last_error = message
        return should_stop


def reload_symbols(debugger, command, result, internal_dict):
    try:
        message = load_symbols(debugger.GetSelectedTarget())
        if message:
            result.AppendMessage(message)
        else:
            result.SetError("Pause speed.exe after CopPlayerAlly.asi has been loaded")
    except (OSError, ValueError, struct.error) as error:
        result.SetError(str(error))


def __lldb_init_module(debugger, internal_dict):
    debugger.HandleCommand("command script add -o -f nfsmw_lldb.reload_symbols cpa-symbols")
    hooks = lldb.SBCommandReturnObject()
    debugger.GetCommandInterpreter().HandleCommand("target stop-hook list", hooks)
    if "nfsmw_lldb.AsiSymbolsHook" not in (hooks.GetOutput() or ""):
        debugger.HandleCommand("target stop-hook add -P nfsmw_lldb.AsiSymbolsHook")
