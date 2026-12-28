package exact.android.app

import android.app.Application
import java.util.function.Consumer

class GeneratedLaunch : Consumer<Application> {
    override fun accept(app: Application) {
        exact.local.reporter.launch(app)
    }
}
