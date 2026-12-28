package exact.android

import android.view.View
import android.view.ViewGroup
import java.util.IdentityHashMap

internal fun ExactNativeViewHost.syncAccessibilityAndInert(
    binding: NativeBinding,
    node: SceneNode,
    isInert: Boolean,
    isDisabled: Boolean,
    isAxHidden: Boolean,
    force: Boolean = false,
) {
    val blocked = isInert || isDisabled
    val pointerNone = node.isPointerNone
    val prevBlocked = binding.isInert || binding.isDisabled
    val prevHideAx = binding.isInert || binding.isAxHidden
    val prevDisabled = binding.isDisabled
    val prevInert = binding.isInert
    val prevAxHidden = binding.isAxHidden
    val hideAx = isInert || isAxHidden
    if (force || binding.isPointerNone != pointerNone) {
        binding.isPointerNone = pointerNone
        binding.container.blockPointer = pointerNone
        if (pointerNone) {
            binding.container.cancelActiveTouch()
        }
    }
    val axMetaChanged = force || prevHideAx != hideAx || prevDisabled != isDisabled ||
        prevAxHidden != isAxHidden || binding.contentDesc != node.label || binding.testId != node.testId
    val interactionChanged = force || prevBlocked != blocked || prevInert != isInert || prevDisabled != isDisabled
    binding.isInert = isInert
    binding.isDisabled = isDisabled
    binding.isAxHidden = isAxHidden
    if (axMetaChanged) {
        binding.contentDesc = node.label
        binding.testId = node.testId
        binding.container.contentDescription = null
    }
    if (interactionChanged) {
        val effectiveBlocked = blocked || binding.isHidden
        binding.container.isEnabled = !isDisabled
        binding.container.blockInteraction = effectiveBlocked
        binding.container.descendantFocusability = if (effectiveBlocked) {
            ViewGroup.FOCUS_BLOCK_DESCENDANTS
        } else {
            ViewGroup.FOCUS_BEFORE_DESCENDANTS
        }
        if (effectiveBlocked) {
            binding.container.cancelActiveTouch()
            binding.container.clearFocus()
        }
        binding.mountedView?.let { syncDisabledAccessibilityProtection(binding, it) }
    }
    if (axMetaChanged) {
        if (!interactionChanged && prevHideAx != hideAx && (isDisabled || hasActiveDisabledProtection(binding))) {
            binding.mountedView?.let { syncDisabledAccessibilityProtection(binding, it) }
        }
        applyContainerAccessibilityMode(binding)
    }
}

private fun ExactNativeViewHost.applyContainerAccessibilityMode(binding: NativeBinding) {
    val mv = binding.mountedView
    val mode = resolveNativeContainerAxMode(
        isHidden = binding.isHidden,
        isInert = binding.isInert,
        isAxHidden = binding.isAxHidden,
        isDisabled = binding.isDisabled,
        hasBypassedProvider = binding.hasBypassedProvider,
        hasMountedView = mv != null,
    )
    binding.container.allowExploreHoverWhenDisabled = mode.allowExploreHoverWhenDisabled
    binding.container.hideAccessibilityHover = mode.hideAccessibilityHover
    if (mode.useDisabledProxy && mv != null) {
        if (binding.savedChildImportantForAx == null) {
            binding.savedChildImportantForAx = mv.importantForAccessibility
        }
        mv.importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
        val proxy = binding.installedProxyDelegate ?: SharedNativeModuleState.ChildAccessibilityDelegate(
            prev = null,
            packageName = packageName,
            canvasView = canvasView,
            getTestId = { binding.testId },
            getLabel = { binding.contentDesc.ifEmpty { binding.mountedView?.contentDescription?.toString().orEmpty() } },
            isDisabled = { true },
            getAnchor = { traversalAnchorFor(binding.nodeId) },
            getView = ::exposedView,
            clipBounds = binding::clipAccessibility,
        ).also { binding.installedProxyDelegate = it }
        if (binding.container.accessibilityDelegate !== proxy) {
            binding.container.accessibilityDelegate = proxy
        }
        binding.disabledProxyActive = true
        binding.container.interceptHoverForDisabledProxy = true
    } else {
        val savedImp = binding.savedChildImportantForAx
        if (savedImp != null && mv != null) {
            binding.savedChildImportantForAx = null
            try {
                mv.importantForAccessibility = savedImp
            } catch (_: Throwable) {
            }
        }
        if (binding.installedProxyDelegate != null &&
            binding.container.accessibilityDelegate === binding.installedProxyDelegate
        ) {
            binding.container.accessibilityDelegate = null
        }
        binding.disabledProxyActive = false
        binding.container.interceptHoverForDisabledProxy = false
    }
    // Keep container non-focusable (`NO`) when exposed so TalkBack stops once on the live
    // child view (preserving child role/state/name via AccessibilityDelegate even when disabled),
    // `YES` when proxying a disabled provider-backed child, and `NO_HIDE_DESCENDANTS` when
    // hidden, inert, or aria-hidden.
    binding.container.importantForAccessibility = mode.containerImportantForAx
}

/** The view, of this host or beside it, that a screen reader reads for a node. */
private fun ExactNativeViewHost.exposedView(id: Int): View? {
    val binding = bindings[id] ?: return if (NODE_VIEWS) canvasView.nodeViews[id] else null
    if (binding.isHidden || binding.isInert || binding.isAxHidden) return null
    return if (binding.disabledProxyActive) binding.container else binding.mountedView
}

internal fun ExactNativeViewHost.reconcileAccessibilityDelegates() {
    if (bindings.isEmpty() || !isAccessibilityEnabled()) return
    for (binding in bindings.values) {
        if (binding.isHidden || binding.isInert || binding.isAxHidden) continue
        binding.mountedView?.let { mv ->
            ensureRootAccessibilityDelegate(binding, mv)
            if (binding.isDisabled) syncDisabledAccessibilityProtection(binding, mv)
        }
    }
}

internal fun ExactNativeViewHost.ensureRootAccessibilityDelegate(binding: NativeBinding, childView: View) {
    val curDelegate = childView.accessibilityDelegate
    if (curDelegate === binding.installedChildDelegate && curDelegate != null) return
    val prevDelegate = if (curDelegate is SharedNativeModuleState.ChildAccessibilityDelegate) {
        binding.prevChildDelegate
    } else {
        curDelegate
    }
    val installedDelegate = SharedNativeModuleState.ChildAccessibilityDelegate(
        prev = prevDelegate,
        packageName = packageName,
        canvasView = canvasView,
        getTestId = { binding.testId },
        getLabel = { binding.contentDesc },
        isDisabled = { binding.isDisabled },
        getAnchor = { traversalAnchorFor(binding.nodeId) },
        getView = ::exposedView,
        clipBounds = binding::clipAccessibility,
    )
    binding.prevChildDelegate = prevDelegate
    binding.installedChildDelegate = installedDelegate
    childView.accessibilityDelegate = installedDelegate
}

internal fun ExactNativeViewHost.syncDisabledAccessibilityProtection(binding: NativeBinding, childView: View) {
    if (binding.isDisabled && !binding.isHidden && !binding.isInert && !binding.isAxHidden) {
        val saved = binding.disabledDescendantDelegates
            ?: IdentityHashMap<View, Pair<View.AccessibilityDelegate?, View.AccessibilityDelegate>>().also {
                binding.disabledDescendantDelegates = it
            }
        SharedNativeModuleState.installDisabledDescendantDelegates(
            root = childView,
            packageName = packageName,
            canvasView = canvasView,
            isDisabled = { binding.isDisabled },
            saved = saved,
        )
        if (isAccessibilityEnabled()) {
            val savedEnabled = binding.disabledBypassEnabled
                ?: IdentityHashMap<View, Boolean>().also { binding.disabledBypassEnabled = it }
            binding.hasBypassedProvider = SharedNativeModuleState.syncDisabledBypassProviders(
                root = childView,
                savedEnabled = savedEnabled,
            )
            binding.disabledLayoutListener = SharedNativeModuleState.attachDisabledLayoutListener(
                binding.container,
                binding.disabledLayoutListener,
            ) {
                if (!destroyed && !shared.destroyed && !binding.isHidden && !binding.isInert && !binding.isAxHidden && binding.isDisabled) {
                    binding.mountedView?.let { mv ->
                        ensureRootAccessibilityDelegate(binding, mv)
                        syncDisabledAccessibilityProtection(binding, mv)
                    }
                }
            }
        } else {
            SharedNativeModuleState.detachDisabledLayoutListener(binding.container, binding.disabledLayoutListener)
            binding.disabledLayoutListener = null
            binding.disabledBypassEnabled?.let {
                SharedNativeModuleState.restoreDisabledBypassProviders(it)
            }
            binding.hasBypassedProvider = false
        }
    } else {
        SharedNativeModuleState.detachDisabledLayoutListener(binding.container, binding.disabledLayoutListener)
        binding.disabledLayoutListener = null
        binding.disabledDescendantDelegates?.let {
            SharedNativeModuleState.restoreDisabledDescendantDelegates(it)
        }
        binding.disabledBypassEnabled?.let {
            SharedNativeModuleState.restoreDisabledBypassProviders(it)
        }
        binding.hasBypassedProvider = false
    }
    applyContainerAccessibilityMode(binding)
}
