package android.os

import java.nio.file.Path

// The JVM has no /proc/self/fd on every test host. Resolve the absolute directory instead.
class ParcelFileDescriptor(val fd: Path) {
    fun close() {}
    companion object {
        fun dup(fd: Path) = ParcelFileDescriptor(fd)
    }
}
