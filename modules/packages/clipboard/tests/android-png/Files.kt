package android.os

import java.io.File

class ParcelFileDescriptor private constructor(val file: File) {
    companion object {
        const val MODE_READ_ONLY = 0x10000000

        @JvmStatic
        fun open(file: File, mode: Int): ParcelFileDescriptor {
            check(mode == MODE_READ_ONLY)
            return ParcelFileDescriptor(file)
        }
    }
}
