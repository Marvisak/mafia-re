"""Run VC6's compiler so that it gives the same object every time.

VC6's code generator (C2.DLL) makes at least one decision from where its heap allocations land: on current Windows
the same compile of LS3DF's `lightmap.cpp` gives one of two codes for `LightMap::m_CreateLM` (a `fidiv` or `fild;
fdivp`), the original's about five times in six, in both engines, whatever the load or the order of the compiles. So
a build, or a variant, can come out wrong by chance. Windows randomizes where a process's memory and its heap
allocations go (ASLR, and the low-fragmentation heap's randomized blocks); the debug heap that a process started
under a debugger gets has no low-fragmentation heap. Started as a debuggee with ASLR off (the process-creation
mitigation policy), the compiler gave the original's code in each of 48 compiles, and every other object of the
engines and the game the same as before.

`call(argv)` runs a command like `subprocess.call`: a VC6 CL.EXE that way, anything else as it is. The compiler
launchers (`autopch.py`, `clswap.py`) start CL through it. A launcher that is itself debugged (`c2trace.py` and the
tools built on it) starts CL plainly, so that debugger sees the compiler.
"""

import ctypes
import os
import struct
import subprocess
import sys
from ctypes import wintypes

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

EXTENDED_STARTUPINFO_PRESENT = 0x00080000
DEBUG_ONLY_THIS_PROCESS = 0x00000002
STARTF_USESTDHANDLES = 0x00000100
PROC_THREAD_ATTRIBUTE_MITIGATION_POLICY = 0x00020007
# Bottom-up and high-entropy randomization and forced relocation of images off
MITIGATION_POLICY = (0x2 << 16) | (0x2 << 20) | (0x2 << 8)
DUPLICATE_SAME_ACCESS = 0x2
INFINITE = 0xFFFFFFFF
EXCEPTION_DEBUG_EVENT, CREATE_PROCESS_DEBUG_EVENT, EXIT_PROCESS_DEBUG_EVENT, LOAD_DLL_DEBUG_EVENT = 1, 3, 5, 6
DBG_CONTINUE, DBG_EXCEPTION_NOT_HANDLED = 0x00010002, 0x80010001
# The loader's initial breakpoints, native and WOW64's, which a debugger continues
BREAKPOINTS = (0x80000003, 0x4000001F)
# DEBUG_EVENT's union follows its three DWORDs, aligned to a pointer
UNION = 16 if ctypes.sizeof(ctypes.c_void_p) == 8 else 12


class STARTUPINFOW(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("lpReserved", wintypes.LPWSTR), ("lpDesktop", wintypes.LPWSTR),
                ("lpTitle", wintypes.LPWSTR), ("dwX", wintypes.DWORD), ("dwY", wintypes.DWORD),
                ("dwXSize", wintypes.DWORD), ("dwYSize", wintypes.DWORD), ("dwXCountChars", wintypes.DWORD),
                ("dwYCountChars", wintypes.DWORD), ("dwFillAttribute", wintypes.DWORD), ("dwFlags", wintypes.DWORD),
                ("wShowWindow", wintypes.WORD), ("cbReserved2", wintypes.WORD), ("lpReserved2", ctypes.c_void_p),
                ("hStdInput", wintypes.HANDLE), ("hStdOutput", wintypes.HANDLE), ("hStdError", wintypes.HANDLE)]


class STARTUPINFOEXW(ctypes.Structure):
    _fields_ = [("StartupInfo", STARTUPINFOW), ("lpAttributeList", ctypes.c_void_p)]


class PROCESS_INFORMATION(ctypes.Structure):
    _fields_ = [("hProcess", wintypes.HANDLE), ("hThread", wintypes.HANDLE), ("dwProcessId", wintypes.DWORD),
                ("dwThreadId", wintypes.DWORD)]


kernel32.InitializeProcThreadAttributeList.argtypes = [ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD,
                                                       ctypes.POINTER(ctypes.c_size_t)]
kernel32.UpdateProcThreadAttribute.argtypes = [ctypes.c_void_p, wintypes.DWORD, ctypes.c_size_t, ctypes.c_void_p,
                                               ctypes.c_size_t, ctypes.c_void_p, ctypes.c_void_p]
kernel32.DeleteProcThreadAttributeList.argtypes = [ctypes.c_void_p]
kernel32.CreateProcessW.argtypes = [wintypes.LPCWSTR, wintypes.LPWSTR, ctypes.c_void_p, ctypes.c_void_p,
                                    wintypes.BOOL, wintypes.DWORD, ctypes.c_void_p, wintypes.LPCWSTR,
                                    ctypes.POINTER(STARTUPINFOEXW), ctypes.POINTER(PROCESS_INFORMATION)]
kernel32.WaitForDebugEvent.argtypes = [ctypes.c_void_p, wintypes.DWORD]
kernel32.ContinueDebugEvent.argtypes = [wintypes.DWORD, wintypes.DWORD, wintypes.DWORD]
kernel32.GetStdHandle.restype = wintypes.HANDLE
kernel32.GetCurrentProcess.restype = wintypes.HANDLE
kernel32.DuplicateHandle.argtypes = [wintypes.HANDLE, wintypes.HANDLE, wintypes.HANDLE,
                                     ctypes.POINTER(wintypes.HANDLE), wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]


def is_compiler(path: str) -> bool:
    return os.path.basename(path).lower() == "cl.exe"


def inheritable(which: int) -> wintypes.HANDLE:
    """An inheritable copy of one of this process's standard handles, or None."""
    handle = kernel32.GetStdHandle(which)
    if not handle or handle == wintypes.HANDLE(-1).value:
        return None
    copy = wintypes.HANDLE()
    me = kernel32.GetCurrentProcess()
    if not kernel32.DuplicateHandle(me, handle, me, ctypes.byref(copy), 0, True, DUPLICATE_SAME_ACCESS):
        return None
    return copy


def debuggee(argv: list[str]) -> int:
    """Run argv as a debuggee with ASLR off and return its exit code."""
    size = ctypes.c_size_t()
    kernel32.InitializeProcThreadAttributeList(None, 1, 0, ctypes.byref(size))
    attributes = ctypes.create_string_buffer(size.value)
    if not kernel32.InitializeProcThreadAttributeList(attributes, 1, 0, ctypes.byref(size)):
        raise ctypes.WinError(ctypes.get_last_error())
    policy = ctypes.c_uint64(MITIGATION_POLICY)
    if not kernel32.UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_MITIGATION_POLICY,
                                              ctypes.byref(policy), ctypes.sizeof(policy), None, None):
        raise ctypes.WinError(ctypes.get_last_error())
    handles = [inheritable(-10), inheritable(-11), inheritable(-12)]
    info = STARTUPINFOEXW()
    info.StartupInfo.cb = ctypes.sizeof(info)
    info.StartupInfo.dwFlags = STARTF_USESTDHANDLES
    info.StartupInfo.hStdInput, info.StartupInfo.hStdOutput, info.StartupInfo.hStdError = handles
    info.lpAttributeList = ctypes.cast(attributes, ctypes.c_void_p)
    process = PROCESS_INFORMATION()
    line = ctypes.create_unicode_buffer(subprocess.list2cmdline(argv))
    try:
        if not kernel32.CreateProcessW(None, line, None, None, True,
                                       EXTENDED_STARTUPINFO_PRESENT | DEBUG_ONLY_THIS_PROCESS, None, None,
                                       ctypes.byref(info), ctypes.byref(process)):
            raise ctypes.WinError(ctypes.get_last_error())
    finally:
        for handle in handles:
            if handle:
                kernel32.CloseHandle(handle)
        kernel32.DeleteProcThreadAttributeList(attributes)
    event = ctypes.create_string_buffer(256)
    while True:
        if not kernel32.WaitForDebugEvent(event, INFINITE):
            raise ctypes.WinError(ctypes.get_last_error())
        code, pid, tid = struct.unpack_from("<III", event.raw, 0)
        status = DBG_CONTINUE
        if code == EXCEPTION_DEBUG_EVENT:
            # Every exception but the loader's breakpoints goes to the debuggee's own handlers
            if struct.unpack_from("<I", event.raw, UNION)[0] not in BREAKPOINTS:
                status = DBG_EXCEPTION_NOT_HANDLED
        elif code in (CREATE_PROCESS_DEBUG_EVENT, LOAD_DLL_DEBUG_EVENT):
            # The debugger gets a handle of each image file, to close
            image = struct.unpack_from("<Q" if UNION == 16 else "<I", event.raw, UNION)[0]
            if image:
                kernel32.CloseHandle(image)
        kernel32.ContinueDebugEvent(pid, tid, status)
        if code == EXIT_PROCESS_DEBUG_EVENT and pid == process.dwProcessId:
            break
    kernel32.WaitForSingleObject(process.hProcess, INFINITE)
    result = wintypes.DWORD()
    kernel32.GetExitCodeProcess(process.hProcess, ctypes.byref(result))
    kernel32.CloseHandle(process.hThread)
    kernel32.CloseHandle(process.hProcess)
    return result.value


def call(argv: list[str]) -> int:
    """subprocess.call for a compiler launcher: CL.EXE as a debuggee with ASLR off, anything else as it is."""
    sys.stdout.flush()
    sys.stderr.flush()
    # Under a debugger already (tools/c2trace.py's, which follows the launcher's children), CL stays its debuggee: a
    # process has one debugger, and that one gives CL the debug heap too
    if is_compiler(argv[0]) and not kernel32.IsDebuggerPresent():
        return debuggee(argv)
    return subprocess.call(argv)


if __name__ == "__main__":
    sys.exit(call(sys.argv[1:]))
