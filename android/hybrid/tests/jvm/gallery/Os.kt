package android.system

import java.nio.file.Files
import java.nio.file.LinkOption
import java.nio.file.Path

object OsConstants {
    fun S_ISDIR(mode: Boolean) = mode
    const val O_RDONLY = 0
    const val O_NONBLOCK = 1
    const val O_NOFOLLOW = 2
}

object Os {
    class Stat(val st_mode: Boolean)
    fun fstat(fd: Path) = Stat(Files.isDirectory(fd))
    fun open(path: String, flags: Int, mode: Int): Path {
        check(flags == (OsConstants.O_NONBLOCK or OsConstants.O_NOFOLLOW))
        return Path.of(path).also { require(Files.isDirectory(it, LinkOption.NOFOLLOW_LINKS)) }
    }
    fun close(fd: Path) {}
}
