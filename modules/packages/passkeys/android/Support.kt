package exact.modules.exact_passkeys

import exact.android.ExactModuleContext

internal suspend fun isSupported(context: ExactModuleContext): Boolean = manager(context) != null
