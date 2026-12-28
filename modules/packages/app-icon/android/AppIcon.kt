package exact.modules.exact_app_icon

import exact.android.ExactModuleContext

internal suspend fun appIcon(context: ExactModuleContext): AppIcon {
    val app = checkNotNull(context.androidContext)
    return AppIcon(available = ICONS.isNotEmpty(), icon = chosenIcon(app), icons = ICONS)
}

internal suspend fun setAppIcon(context: ExactModuleContext, icon: String?): AppIcon {
    require(icon == null || icon in ICONS) { "app.json has no alternate icon named $icon" }
    showIcon(checkNotNull(context.androidContext), icon)
    return appIcon(context)
}
