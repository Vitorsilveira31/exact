//! Single changes that the bar item walk must detect.
pub(super) const SEEDS: &[(&str, &str, &str)] = &[
        (
            "badge.title = change.fallback",
            "",
            "removed badge retained a stale image",
        ),
        (
            "if retained, old.controller",
            "if false, retained, old.controller",
            "relabel rewrote the bar lists",
        ),
        (
            "updateLeadingTitleStyle(item)",
            "",
            "leading title missed a change in text size",
        ),
        (
            "mode == 3 || mode == 2 && index >= 2",
            "mode >= 2 && index >= 2",
            "a clear bar must keep no background",
        ),
        (
            "dimTop(scroll, false)",
            "",
            "a clear bar must not dim the page",
        ),
        (
            "dimTop(edge, true)",
            "",
            "another bar must dim the page again",
        ),
        (
            "appearance.configureWithOpaqueBackground()",
            "",
            "an opaque bar must cover the page at every position",
        ),
        (
            "let ink = barInk(ground, barTraits(host, node, bar))",
            "let ink: UIColor? = nil",
            "a dark sheet must have a light title",
        ),
        (
            "let own = style == .unspecified ?",
            "let own = true ?",
            "a dark page corrected the title of its dark bar",
        ),
        (
            "case .inherit: next = scene.parent(id)",
            "case .inherit: return .unspecified",
            "a bar missed a scheme around its page",
        ),
        (
            "for view in [stack, content] {",
            "for view in [stack] {",
            "the page behind a bar must have the scheme of the bar",
        ),
        (
            "nav.topViewController === page\n  else { return false }",
            "true\n  else { return false }",
            "a page below the top changed the bar",
        ),
        (
            "if held { old.overrideUserInterfaceStyle = outerStyle(nav.view, host) }",
            "",
            "the departing page changed colours",
        ),
        (
            "if change.isCancelled, let host, let nav, let from",
            "if false, let host, let nav, let from",
            "a cancelled swipe kept the next scheme",
        ),
        (
            "let inherited = super.preferredStatusBarStyle",
            "let inherited = UIStatusBarStyle.default",
            "the bar overrode the window clock",
        ),
        (
            "style == .dark ? under > 0.3 : under < 0.1",
            "style == .dark ? under > 0.3 : under < 0.5",
            "a title readable on grey hid the background of the app",
        ),
        (
            "index >= 2, weight == 0, saved[index] ?? base == nil",
            "false",
            "a light title must keep the bar clear at the top",
        ),
        (
            "let fills = opaque && entry.modal_group != 0",
            "let fills = opaque",
            "a page outside a sheet coloured its bar",
        ),
        (
            "if let color = ground?.color { appearance.backgroundColor = color }",
            "",
            "an opaque bar must take the sheet's colour",
        ),
        (
            "if opaque, ground?.color == nil { onPage = false }",
            "",
            "an opaque bar outside a sheet has the system's title",
        ),
        (
            "large, index == 2 { opaque = false }",
            "large, index == 2 {}",
            "an opaque bar must not cover a large title",
        ),
        (
            "projectTitleEditor(self, controller, routeNode, hasHeader ? chrome?.header : nil, in: s)",
            "",
            "missing Rename menu",
        ),
        (
            "projectWordmark(self, controller, chrome)",
            "",
            "missing inline wordmark",
        ),
        (
            "prepareLeadingTitle(c, arranged ? nil : row)",
            "",
            "missing leading heading",
        ),
        (
            "if row.flags & chromeSegmentFlag != 0 { segments.append(id) }",
            "",
            "missing title segments",
        ),
        (
            "(2048 | chromeSegmentFlag)",
            "2048",
            "a tab became a bar button",
        ),
        (
            "arranged ? nil : row",
            "row",
            "arrangement kept a second heading beside its large title",
        ),
        (
            "let hidden = page.toolbarItems?.isEmpty != false",
            "let hidden = true",
            "bottom tools must appear once below a page with a hidden title",
        ),
        (
            "$0.search ? searchToolbarItem(bar) : makeBarItem($0)",
            "makeBarItem($0)",
            "search must stand between the bottom actions",
        ),
        (
            "item.search || (itemsByNode",
            "(itemsByNode",
            "an unchanged search must leave the toolbar items alone",
        ),
        (
            "search ? 1 << 6 : row.flags",
            "row.flags",
            "an unchanged search must leave the toolbar items alone",
        ),
        (
            "$0.search ? searchToolbarItem(bar) != nil :",
            "!$0.search &&",
            "a toolbar that draws only search must show",
        ),
        (
            "$0.search ? searchToolbarItem(bar) != nil :",
            "$0.search ||",
            "a toolbar must hide when only spacers are left",
        ),
        (
            "setBarHidden(nav, hidden, animated: animated)",
            "setBarHidden(nav, hidden)",
            "pop left the Back button over the root",
        ),
        (
            "if reveal { nav.setNavigationBarHidden(false, animated: true) }",
            "if reveal { nav.setNavigationBarHidden(false, animated: false) }",
            "push missed the animated bar reveal",
        ),
        (
            "orderParents.contains(ObjectIdentifier(parent))\n        {",
            "true\n        {",
            "navigation raised the document above native scroll chrome",
        ),
        (
            "tintColor = ink.map { host.packedControlColour($0.light, $0.dark) }",
            "",
            "symbol item lost its authored foreground",
        ),
        (
            "if !applyBarConfirmation(self, scene, id)",
            "if true",
            "missing confirmation prominence",
        ),
        (
            "applyBarPriority(barButton, item.flags)",
            "",
            "stale bar priority",
        ),
        (
            "installBarPlacements(bar, placed(1), placed(2))",
            "",
            "lost reserved navigation commands",
        ),
        (
            "applyBarAxis(barButton, item.flags)",
            "",
            "stale bar axis",
        ),
        (
            "a.flags, a.search)\n      == (b.group, b.id, b.generation, b.flags, b.search)",
            "a.flags & ~(3 << 18), a.search)\n      == (b.group, b.id, b.generation, b.flags & ~(3 << 18), b.search)",
            "stale bar axis",
        ),
        (
            "a.flags, a.search)\n      == (b.group, b.id, b.generation, b.flags, b.search)",
            "a.flags & ~(3 << 21), a.search)\n      == (b.group, b.id, b.generation, b.flags & ~(3 << 21), b.search)",
            "stale bar priority",
        ),
        (
            "a.flags, a.search)\n      == (b.group, b.id, b.generation, b.flags, b.search)",
            "a.flags & ~(3 << 23), a.search)\n      == (b.group, b.id, b.generation, b.flags & ~(3 << 23), b.search)",
            "retired commands still occupy the navigation bar",
        ),
        (
            "applyBarProminence(self, scene, id)",
            "",
            "missing bar prominence",
        ),
        (
            ", item.customView == nil else { return }",
            " else { return }",
            "status update read a button face",
        ),
        (
            "guard next != foreground else { return }",
            "guard foreground == nil else { return }",
            "foreground change missed or replaced the symbol item",
        ),
        (
            "s.role(id) == .group ? id : group",
            "group",
            "nested toolbar group lost its boundary",
        ),
        (
            "item is ProjectedBarButton ? replacements.next() : item",
            "item is ProjectedBarButton ? replacements.next() : nil",
            "scoped update lost a trailing menu",
        ),
        (
            "replacingProjectedButtons(left, with: leftItems, grouped: grouped)",
            "(projecting ? replacingProjectedButtons(left, with: leftItems, grouped: grouped) : nil)",
            "withdrawing a header must leave module items in place",
        ),
        (
            "right, with: sig.trailing.reversed()",
            "nil, with: sig.trailing.reversed()",
            "scoped update lost a trailing menu",
        ),
        (
            "left, with: leftItems",
            "nil, with: leftItems",
            "scoped update lost a leading menu",
        ),
        (
            "updateAppearance(traits, on: bar)",
            "updateAppearance(traits, on: controller?.navigationController?.navigationBar ?? UINavigationBar())",
            "unattached item lost the destination bar",
        ),
        (
            "let next = row?.title_weight ?? 0",
            "let next: UInt32 = 0",
            "inline heading lost its weight",
        ),
        (
            "projectNativeNavigationItem(self, controller)",
            "_ = controller",
            "module missed a projected title",
        ),
        (
            "r.table == SceneTable.node.rawValue || ",
            "",
            "removed button lost its route",
        ),
        (
            "if let old = chromeItemRoute(row.node) { routes.insert(old) }",
            "_ = row",
            "button move missed a route",
        ),
        (
            "chromeItemRoute(id) == routeNode,",
            "",
            "old route dispatched a moved button",
        ),
        (
            "if buttons[item.id] == item { continue }",
            "",
            "sibling edit interrupted the Settings action",
        ),
        (
            "prior.leading.allSatisfy(owns)",
            "true",
            "reactivated tab lost its action",
        ),
        (
            "routes[key] == e.signature.route",
            "routes[key] != nil",
            "inactive visit swap revived the old action",
        ),
        (
            "entries[ObjectIdentifier(owner)]?.signature.route == row.route",
            "row.route != 0 && entries[ObjectIdentifier(owner)] != nil",
            "inactive move revived the old action",
        ),
        (
            "if changed || nodesRemoved || !itemRoutes.isEmpty {",
            "if changed || nodesRemoved {",
            "inactive removal revived the old action",
        ),
        (
            "guard owns(item)",
            "guard owns(item) || (next != nil && prior.route != next?.route)",
            "swapping routes evicted a live action",
        ),
        (
            "let barButton, projectedBarItems[id] === barButton,",
            "",
            "returning to a route revived a stale action",
        ),
        (
            "prior == next,",
            "prior.leading == next?.leading, prior.trailing == next?.trailing, prior.back == next?.back,",
            "retag lost the current button action",
        ),
        (
            "$0.projected = false }",
            "$0.projected = true }",
            "module received an inactive route",
        ),
        (
            "let bar = controller.navigationController?.navigationBar else",
            "let bar = (controller.navigationController?.navigationBar ?? UINavigationBar()) as UINavigationBar? else",
            "module received a detached controller",
        ),
        (
            "|| needsAppearance {",
            "{",
            "reactivated title missed the new bar material",
        ),
        (
            "(touched != nil || title.needsAppearance)",
            "(touched != nil)",
            "search lost the deferred subtitle",
        ),
        (
            "touched.contains(title.subtitle)",
            "false",
            "subtitle update lost nonbreaking space",
        ),
        (
            "let clear = mode == 3 || mode == 2 && index >= 2",
            "let clear = mode == 3",
            "styled edge stopped being transparent",
        ),
        (
            "item.image = face.render()",
            "item.image = nil",
            "a loading badge became a text button",
        ),
        (
            "parts.isEmpty && radius > 0",
            "false",
            "an empty badge must keep its fill and spoken name",
        ),
        (
            "scene.node(id)?.generation == generation",
            "true",
            "stale image generation reached a badge",
        ),
        (
            "projectChromeBadge(host, button, item)",
            "_ = item",
            "a late photo missed or replaced its items",
        ),
        (
            "cornerRadius: radius).addClip()",
            "cornerRadius: 0).addClip()",
            "photo lost its circle or cover crop",
        ),
        (
            "let traits = badgeTraits(host, box)",
            "let traits = host.traitCollection",
            "a badge kept the colours of the app",
        ),
        (
            "if repaint || !changed.isEmpty",
            "if !changed.isEmpty",
            "a badge kept the colours of its page",
        ),
        (
            "if repaint || !changed.isEmpty { refreshChromeBadges(host, nil, nil) }",
            "",
            "a badge kept the colours of the app",
        ),
        (
            "case .scaleAspectFill: factor = max",
            "case .scaleAspectFill: factor = min",
            "photo lost its circle or cover crop",
        ),
        (
            "let hides = face != nil && !glass",
            "let hides = false",
            "plain badge gained a glass background",
        ),
        (
            "let glass = barHasGlass(host, id)",
            "let glass = false",
            "badge needs its own glass",
        ),
        (
            "item.sharesBackground = !glass",
            "item.sharesBackground = false",
            "removed glass left a separate item",
        ),
        (
            "guard old?.face != face else { return }",
            "guard face.picture != nil || old?.face != face else { return }",
            "unchanged photo redrew",
        ),
        (
            "text = value",
            "text = \"A\"",
            "updated badge initial did not draw",
        ),
        (
            "item.image = old.image",
            "_ = old.image",
            "removed badge retained a stale image",
        ),
    ];

pub(super) const MENU_SEEDS: &[(&str, &str, &str)] = &[
    (
        "screen.inShortcutPresentation(scene, id),",
        "",
        "dialog left its presenter active",
    ),
    (
        "let target = targets[String(host.identity)]",
        "let target = targets.values.first",
        "replacement session inherited a command",
    ),
    (
        "node.generation == target[1],",
        "true,",
        "replacement button inherited a command",
    ),
    (
        "guard host === soleSession, resolve(command) == button else { return }",
        "",
        "composition rebound a placed command",
    ),
    (
        "if usesShortcutMenu { UIMenuSystem.main.setNeedsRebuild() }",
        "",
        "discarded session kept its menu",
    ),
    (
        "|| exact_snapshot_native_chrome_control_exposed(scene.raw, id)",
        "",
        "missing placed bar command",
    ),
];
