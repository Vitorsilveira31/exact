"""An activity-only store update keeps the approved app and extension. mobile_products.py runs this."""
import json
from pathlib import Path
import plistlib
import runpy
import sys
from types import SimpleNamespace
from unittest.mock import patch

import mobile_release as release
import mobile_worker as worker


class ActivityRepack:
    def activity_tools(self, *cmd):
        tool, path = cmd[1], Path(cmd[-1])
        if tool == "vtool":
            return "platform IOS\nminos 16.0\nsdk 27.2\n"
        if tool == "otool":
            return ""
        self.assertEqual(tool, "dwarfdump")
        return "UUID: " + ("AA" if "Train" in path.name else "BB") + " (arm64)"

    def activity_extension(self, app, info, identifier, symbols):
        extension = app / "PlugIns/Train.appex"
        extension.mkdir(parents=True)
        plugin = dict(info, CFBundleIdentifier=identifier, CFBundleExecutable="Train",
                      CFBundlePackageType="XPC!", NSExtension={
                          "NSExtensionPointIdentifier": "com.apple.widgetkit-extension"})
        plist = extension / "Info.plist"
        plist.write_bytes(plistlib.dumps(plugin))
        (extension / "Train").write_bytes(b"extension")
        dwarf = symbols / "Train.appex.dSYM/Contents/Resources/DWARF/Train"
        dwarf.parent.mkdir(parents=True)
        dwarf.write_bytes(b"symbols")
        return extension, plugin, plist, dwarf

    def compile_activity(self, command, cwd, status=0, template="a" * 64, **changes):
        plan = command[-1]
        entry = plan.parent / "source/app.contract"
        self.assertFalse((entry.parent / ".exact3/feedback").exists())
        self.assertEqual(cwd, worker.ROOT)
        self.assertEqual(command, ["cargo", "run", "--locked", "--offline", "--quiet",
                                   "-p", "contract", "--bin", "contract", "--", "build",
                                   entry, "--target", "ios", "--entry", "train", "-o", plan])
        data = entry.read_bytes()
        plan.write_bytes(data)
        record = dict(role="activity", digest=release.digest(data))
        if template:
            record["text_template"] = template
        plan.with_suffix(".plan.admission.json").write_bytes(release.encode({**record, **changes}))
        return SimpleNamespace(returncode=status)

    def test_ios_repack_build_archive_and_update(self):
        root, meta, app, info = self.unsigned_archive()
        archive = root / "App.xcarchive"
        symbols = archive / "dSYMs"
        icons = info.pop("CFBundleIcons")
        info["UIDeviceFamily"] = [1]
        (app / "Info.plist").write_bytes(plistlib.dumps(info))
        (app / "Assets.car").unlink()
        extension, *_ = self.activity_extension(app, info, "org.exact.skeleton.widgets", symbols)
        record = app.with_name(release.EXPRESSION_RECORD)
        record.write_bytes(b"linked bodies")
        source = self.app / "app.contract"
        source.write_bytes(b"Before")
        manifest = self.app / "app.json"
        config = dict(id=meta["id"], name=meta["name"], live_activities=[{"kind": "train"}])
        manifest.write_bytes(release.encode(config))
        icon = self.root / "icon.png"
        icon.write_bytes(b"icon")
        base = self.root / "base"

        def tools(*cmd):
            if cmd[0] == "git":
                return meta["compiler"]
            if cmd[0] == "sips":
                return "  pixelWidth: 1024\n  pixelHeight: 1024\n  hasAlpha: no\n  format: png\n"
            if cmd[-1] == "--show-sdk-version":
                return "27.2"
            return self.activity_tools(*cmd)

        def build(command, cwd, **kwargs):
            if command[0] == "xcodebuild":
                output = command[command.index("-archivePath") + 1]
                product = output / app.relative_to(archive)
                worker.shutil.copytree(cwd / "Files", product)
                worker.shutil.copyfile(archive / "Info.plist", output / "Info.plist")
                plist = plistlib.loads((cwd / "App.plist").read_bytes())
                plist.update(UIDeviceFamily=[1], CFBundleIcons=icons)
                (product / "Info.plist").write_bytes(plistlib.dumps(plist))
                (product / "Assets.car").write_bytes(b"icon")
            elif "--entry" in command:
                return self.compile_activity(command, cwd)
            else:
                env = kwargs["env"]
                self.assertEqual(env["EXACT_DEVICE_ICON_OWNER"], "xcode")
                dsym = Path(env["EXACT_DEVICE_DSYM"])
                self.assertEqual(Path(env["EXACT_DEVICE_ICON_CATALOG"]), dsym.parent / "Package/Assets.xcassets")
                entry = command[command.index("--app") + 1]
                source.write_bytes(b"temporary edit")
                try:
                    self.assertEqual(entry.read_bytes(), b"Before")
                finally:
                    source.write_bytes(b"Before")
                self.assertEqual(json.loads(entry.with_name("app.json").read_bytes())["app"]["id"], meta["id"])
                worker.shutil.copytree(symbols / "Hello.app.dSYM", dsym)
                worker.shutil.copytree(symbols / "Train.appex.dSYM", dsym.with_name("Train.appex.dSYM"))
                receipt = {"result": {"bundle": str(app)}, "artifacts": [
                    {"path": str(p), "revision": "sha256:" + release.sha(p)} for p in (app / "hello.plan", record)]}
                return SimpleNamespace(returncode=0, stdout=json.dumps(receipt))
            return SimpleNamespace(returncode=0)

        def invoke(out, *flags):
            argv = ["mobile_worker.py", "ios-repack", str(self.app), "--version", "1.0",
                    "--build-number", "1", "--out", str(out), *map(str, flags)]
            with patch.object(sys, "argv", argv), patch.object(release, "run", side_effect=tools), \
                 patch("mobile_worker.subprocess.run", side_effect=build), patch("builtins.print") as report:
                runpy.run_path(worker.__file__, run_name="__main__")
            return json.loads(report.call_args.args[0])["expect"]

        flags = ["--icon", icon, "--privacy", app / "PrivacyInfo.xcprivacy"]
        invalid_flags = [flags[:2], flags[2:]]
        invalid_flags.extend(flags + [key, "other"] for key in ("--expect", "--compiler", "--plan-sha256"))
        for invalid in invalid_flags:
            with self.subTest(invalid), self.assertRaisesRegex(SystemExit, "--build-archive"):
                invoke(base, "--build-archive", *invalid)
            self.assertFalse(base.exists())
        with self.assertRaisesRegex(SystemExit, "host.ios.widgetBundle"):
            invoke(base, "--build-archive", *flags)
        config["host"] = {"ios": {"widgetBundle": "Widgets"}}
        manifest.write_bytes(release.encode(config))
        approval = invoke(base, "--build-archive", *flags)
        before = release.verify(base, approval)
        self.assertEqual(before["extension"], meta["id"] + ".widgets")
        self.assertEqual(manifest.read_bytes(), release.encode(config))
        source.write_bytes(b"Longer departure label")
        updated = self.root / "updated"
        reuse = ["--base", base, "--expect", approval]
        for extra in (flags[:2], flags[2:]):
            with self.subTest(extra), self.assertRaisesRegex(SystemExit, "Only --build-archive"):
                invoke(updated, *reuse, *extra)
        after = release.verify(updated, invoke(updated, *reuse))
        self.assertEqual(after["files"][record.name], before["files"][record.name])
        for bundle in (app, extension):
            path = bundle.relative_to(root) / "plans/train.plan"
            self.assertEqual((base / path).read_bytes(), b"Before")
            self.assertEqual((updated / path).read_bytes(), source.read_bytes())

    def test_build_activity_archive_from_device_product(self):
        root, meta, app, info = self.unsigned_archive()
        meta.update(product="ios-repack", native="uuid", plan="digest")
        extension = app / "PlugIns/ExactWidgets.appex"
        extension.mkdir(parents=True)
        plugin = extension / "Info.plist"
        plugin.write_bytes(plistlib.dumps({"CFBundleIdentifier": "org.exact.skeleton.widgets"}))
        info.pop("CFBundleIcons")
        info["UIDeviceFamily"] = [1]
        (app / "Info.plist").write_bytes(plistlib.dumps(info))
        (app / "Assets.car").unlink()
        work = self.root / "work"
        (work / "Package").mkdir(parents=True)
        args = SimpleNamespace(icon=self.root / "icon", privacy=app / "PrivacyInfo.xcprivacy")
        args.icon.write_bytes(b"icon")
        archive = root / "App.xcarchive"
        symbols = archive / "dSYMs/Hello.app.dSYM"
        debug = work / "ExactWidgets.appex.dSYM"
        debug.mkdir()
        (debug / "symbols").write_bytes(b"debug info")
        dest = self.root / "built"
        output = dest / archive.name
        product = output / app.relative_to(archive)

        def xcodebuild(command, cwd, **_):
            worker.shutil.copytree(cwd / "Files", product)
            (product / "Info.plist").write_bytes((app / "Info.plist").read_bytes())

        picture = "  pixelWidth: 1024\n  pixelHeight: 1024\n  hasAlpha: no\n  format: png\n"
        with patch.object(worker, "device_product", return_value=(app, symbols)), \
             patch.object(worker, "run", side_effect=["27.3", picture, "27.3"]), \
             patch("mobile_worker.subprocess.run", side_effect=xcodebuild), \
             patch.object(release, "apple_archive", return_value=("uuid", "digest")):
            worker.build_activity_archive(args, self.app, work, dest, meta, "train", b"Train")
            self.assertTrue(plistlib.loads((product / "Info.plist").read_bytes())["NSSupportsLiveActivities"])
            widget = product / extension.relative_to(app)
            stamped = plistlib.loads((widget / "Info.plist").read_bytes())
            self.assertEqual(stamped["CFBundleIdentifier"], meta["id"] + ".widgets")
            self.assertEqual(stamped["CFBundleVersion"], meta["build"])
            self.assertEqual(stamped["CFBundleShortVersionString"], meta["version"])
            for bundle in (product, widget):
                self.assertEqual((bundle / "plans/train.plan").read_bytes(), b"Train")
            for original in (symbols, debug):
                self.assertEqual(release.inventory(output / "dSYMs" / original.name),
                                 release.inventory(original))
            with self.assertRaisesRegex(ValueError, "plans/train.plan"):
                worker.build_activity_archive(args, self.app, work, dest, meta, "train", b"Other")

    def test_activity_repack_preserves_the_approved_device_pair(self):
        root, meta, app, info = self.unsigned_archive()
        archive = root / "App.xcarchive"
        info["NSSupportsLiveActivities"] = True
        (app / "Info.plist").write_bytes(plistlib.dumps(info))
        extension, plugin, plist, dwarf = self.activity_extension(
            app, info, meta["id"] + ".train", archive / "dSYMs")
        for bundle in (app, extension):
            (bundle / "plans").mkdir()
            (bundle / "plans/train.plan").write_bytes(b"Before")
        (self.app / "app.json").write_bytes(release.encode({
            "app": {"id": meta["id"], "name": meta["name"]}, "live_activities": [{"kind": "train"}]}))
        source = self.app / "app.contract"
        source.write_bytes(b"Before")
        base = self.root / "base"
        args = SimpleNamespace(kind="ios-repack", app=self.app, version="1.0", build_number="1",
                               out=base, rehearsal=False, archive=archive, base=None, expect=None,
                               build_archive=False, icon=None, privacy=None,
                               compiler=meta["compiler"], plan_sha256=meta["plan"])

        def build(**changes):
            def compile_entry(command, cwd, stdout):
                return self.compile_activity(command, cwd, **changes)

            with patch.object(worker, "run", return_value=meta["compiler"]), \
                 patch.object(release, "run", side_effect=self.activity_tools), \
                 patch("mobile_worker.subprocess.run", side_effect=compile_entry), \
                 patch("builtins.print") as report:
                worker.prepare(args)
            return json.loads(report.call_args.args[0])["expect"]

        for pair in [["app", "wrong"], ["app", "app", "extension", "wrong"]]:
            with patch.object(release, "uuid", side_effect=pair), self.assertRaisesRegex(ValueError, "dSYM"):
                build()
            self.assertFalse(base.exists())
        for field, value in [("CFBundleIdentifier", "dev.other.train"), ("CFBundleVersion", "2"),
                             ("NSExtension", "widget"), ("NSExtension", [])]:
            plist.write_bytes(plistlib.dumps({**plugin, field: value}))
            with self.subTest(field), self.assertRaisesRegex(ValueError, "WidgetKit"):
                build()
            plist.write_bytes(plistlib.dumps(plugin))
        for path, reason in [(extension / "embedded.mobileprovision", "unsigned"),
                             (app / "hello.plan.admission.json", "admission"),
                             (extension / "plans/debug.admission.json", "admission")]:
            args.out = self.root / path.name
            path.touch()
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, reason):
                build()
            path.unlink()
        args.out = base
        source.write_bytes(b"Stale")
        with self.assertRaisesRegex(ValueError, "plans/train.plan"):
            build()
        source.write_bytes(b"Before")
        approval = build()
        args.base, args.archive, args.expect = base, None, approval
        args.compiler = args.plan_sha256 = None
        source.write_bytes(b"Longer departure label")
        args.out = self.root / "updated"
        feedback = self.app / ".exact3/feedback/log"
        feedback.parent.mkdir(parents=True)
        feedback.write_bytes(b"local feedback")
        new = build()
        self.assertNotEqual(new, approval)
        before = release.verify(base, approval)["files"]
        after = release.verify(args.out, new)["files"]
        self.assertEqual(before.keys(), after.keys())
        changed = {k for k in before if before[k] != after[k]}
        self.assertEqual(changed, {str((p / "plans/train.plan").relative_to(root))
                                   for p in (app, extension)})
        for name in changed:
            self.assertEqual((args.out / name).read_bytes(), source.read_bytes())
        args.out = self.root / "refused"
        for change, reason in [(dict(status=1), "build errors"), (dict(role="widget"), "admission"),
                               (dict(digest="0" * 64), "admission"), (dict(template=None), "plain text"),
                               (dict(template="b" * 64), "inputs")]:
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, reason):
                build(**change)
            self.assertFalse(args.out.exists())
        with self.assertRaisesRegex(ValueError, "product"):
            release.approve(self.app, base, approval, "ios", "", "")
        args.expect = new
        with self.assertRaisesRegex(ValueError, "approval mismatch"):
            build()
        args.expect = approval
        args.rehearsal = True
        with self.assertRaisesRegex(ValueError, "new release archive"):
            build()
        args.rehearsal = False
        for name, path, reason in [
            ("source", self.app / "app.ts", "inputs"),
            ("native", self.app / "Service.swift", "inputs"),
            ("identity", base / plist.relative_to(root), "contents changed"),
            ("symbols", base / dwarf.relative_to(root), "contents changed"),
            ("binary", base / (extension / "Train").relative_to(root), "contents changed"),
        ]:
            old = path.read_bytes() if path.exists() else None
            path.write_bytes(b"another build")
            with self.subTest(name), self.assertRaisesRegex(ValueError, reason):
                build()
            self.assertFalse(args.out.exists())
            if old is None:
                path.unlink()
            else:
                path.write_bytes(old)
