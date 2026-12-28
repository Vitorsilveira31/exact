package androidx.car.app;

import android.app.Service;
import android.content.Intent;
import android.os.Binder;
import android.os.IBinder;
import android.os.Parcel;
import androidx.car.app.validation.HostValidator;

/**
 * The Car App Library as far as a bind reaches it. A transaction creates the session without asking
 * whether the handshake took place, as `onAppCreate` of the library does. It is Java like the
 * library, because Kotlin reads `final` from its own metadata and not from the method.
 */
public abstract class CarAppService extends Service {
    @Override
    public final synchronized IBinder onBind(Intent intent) {
        return new Binder() {
            @Override
            protected boolean onTransact(int code, Parcel data, Parcel reply, int flags) {
                onCreateSession();
                return true;
            }
        };
    }

    public int unbinds;

    public boolean onUnbind(Intent intent) {
        unbinds++;
        return false;
    }

    public abstract HostValidator createHostValidator();

    public Session onCreateSession() {
        throw new IllegalStateException("Override onCreateSession.");
    }
}
