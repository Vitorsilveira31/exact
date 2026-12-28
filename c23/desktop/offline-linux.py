"""Start a trusted GTK client without IP sockets, keeping its PID for xdotool.

Run the filter here, outside the comparison process. In particular Xvfb,
the screen capture tools and subsequent runs keep their original environment.
"""

import ctypes as c
import errno
import os
import socket
import sys


def restrict_sockets():
    class Comparison(c.Structure):
        _fields_ = [("arg", c.c_uint), ("op", c.c_int), ("a", c.c_uint64), ("b", c.c_uint64)]

    # seccomp.h: default allow, EACCES for socket(domain != AF_UNIX, ...).
    allow, deny, not_equal = 0x7fff0000, 0x00050000 | errno.EACCES, 1
    lib = c.CDLL("libseccomp.so.2")
    lib.seccomp_init.argtypes = [c.c_uint]
    lib.seccomp_init.restype = c.c_void_p
    lib.seccomp_syscall_resolve_name.argtypes = [c.c_char_p]
    lib.seccomp_rule_add_array.argtypes = [c.c_void_p, c.c_uint, c.c_int, c.c_uint, c.POINTER(Comparison)]
    lib.seccomp_load.argtypes = [c.c_void_p]
    lib.seccomp_release.argtypes = [c.c_void_p]
    lib.seccomp_release.restype = None
    ctx = lib.seccomp_init(allow)
    if not ctx:
        raise RuntimeError("cannot initialize seccomp")
    try:
        syscall = lib.seccomp_syscall_resolve_name(b"socket")
        if syscall < 0:
            raise RuntimeError("cannot resolve the socket syscall")
        domain = Comparison(0, not_equal, socket.AF_UNIX, 0)
        error = lib.seccomp_rule_add_array(ctx, deny, syscall, 1, c.byref(domain))
        if error or (error := lib.seccomp_load(ctx)):
            raise OSError(-error, os.strerror(-error))
    finally:
        lib.seccomp_release(ctx)

    # Verify both directions before exec. No test socket sends any traffic.
    with socket.socket(socket.AF_UNIX):
        pass
    for family in (socket.AF_INET, socket.AF_INET6):
        try:
            with socket.socket(family, socket.SOCK_DGRAM):
                raise RuntimeError(f"{family.name} sockets are still available")
        except PermissionError as exc:
            if exc.errno != errno.EACCES:
                raise


if __name__ == "__main__":
    try:
        restrict_sockets()
    except (AttributeError, OSError, RuntimeError) as error:
        sys.exit(f"--offline requires libseccomp.so.2 and working seccomp filters: {error}")
    if sys.argv[1] != "--check":
        os.execv(sys.argv[1], [sys.argv[1]])
