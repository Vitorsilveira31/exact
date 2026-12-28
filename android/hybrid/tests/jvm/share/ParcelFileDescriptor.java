package android.os;

import java.io.File;

public record ParcelFileDescriptor(File file, int mode) {
    public static ParcelFileDescriptor open(File file, int mode) {
        return new ParcelFileDescriptor(file, mode);
    }
}
