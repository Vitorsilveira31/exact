"""Icon inputs, device families and the watch app of the iOS worker and its Xcode target. mobile_products.py runs these tests."""
from pathlib import Path
import plistlib
from types import SimpleNamespace
from unittest.mock import patch

import mobile_worker as worker


class ArchiveIcons:
    def test_apple_worker_builds_from_the_checkout_and_leaves_archive_icons_to_xcode(self):
        # A job can start outside the checkout with a different default Rust.
        with patch("mobile_worker.subprocess.run") as invocation:
            invocation.return_value = SimpleNamespace(returncode=1, stdout=b"")
            with self.assertRaisesRegex(ValueError, "device host"):
                worker.ios_payload(self.app, self.root, self.root, {"product": "ios-payload"})
            self.assertEqual(invocation.call_args.kwargs["cwd"], worker.ROOT)
            self.assertIn(self.app / "app.contract", invocation.call_args.args[0])
            self.assertEqual(invocation.call_args.kwargs["env"].get("EXACT_DEVICE_ICON_OWNER"), "linker")
            with self.assertRaisesRegex(ValueError, "device host"):
                worker.device_product(self.app, self.root, self.root, {"product": "ios"})
            env = invocation.call_args.kwargs["env"]
            self.assertEqual(env["EXACT_DEVICE_ICON_OWNER"], "xcode")
            self.assertEqual(Path(env["EXACT_DEVICE_ICON_CATALOG"]), self.root / "Package/Assets.xcassets")

    def test_device_archive_project_uses_product_executable_and_app_scheme(self):
        info = {"CFBundleExecutable": "Plant Life", "MinimumOSVersion": "17.0"}
        meta = {"id": "org.example.plant-life"}
        for name in ("Alt", "AppIcon"):
            (self.root / "Assets.xcassets" / f"{name}.appiconset").mkdir(parents=True)
        project = worker.archive_project(self.root, info, meta, [1, 2])
        pbx = plistlib.loads((project / "project.pbxproj").read_bytes())
        objects = pbx["objects"].values()
        file_ref = next(o for o in objects if o.get("isa") == "PBXFileReference"
                        and o.get("explicitFileType") == "wrapper.application")
        target = next(o for o in objects if o.get("isa") == "PBXNativeTarget")
        config = pbx["objects"][pbx["objects"][target["buildConfigurationList"]]["buildConfigurations"][0]]
        self.assertEqual(file_ref["path"], "Plant Life.app")
        self.assertEqual(target["name"], "App")
        self.assertEqual(target["productName"], "Plant Life")
        self.assertEqual(config["buildSettings"]["PRODUCT_NAME"], "Plant Life")
        self.assertEqual(config["buildSettings"]["ASSETCATALOG_COMPILER_ALTERNATE_APPICON_NAMES"], ["Alt"])

        copied = self.root / "Plant Life.app"
        copied.mkdir()
        (copied / "Info.plist").write_bytes(plistlib.dumps(info))
        privacy = self.root / "PrivacyInfo.xcprivacy"
        privacy.write_bytes(plistlib.dumps({}))
        with self.assertRaisesRegex(ValueError, "unexpected device executable"):
            worker.package_device(copied, self.root, self.root / "work", self.root / "dest",
                                  meta, self.root / "icon.png", privacy)
        (copied / "Plant Life").write_bytes(b"bin")
        (copied / "Info.plist").write_bytes(
            plistlib.dumps(dict(info, MinimumOSVersion="bad"))
        )
        with self.assertRaisesRegex(ValueError, "invalid device version"):
            worker.package_device(copied, self.root, self.root / "work", self.root / "dest",
                                  meta, self.root / "icon.png", privacy)
        (copied / "Info.plist").write_bytes(plistlib.dumps(info))
        (copied / "Assets.car").write_bytes(b"prelinked icon")
        with self.assertRaisesRegex(ValueError, "prelinked"):
            worker.package_device(copied, self.root, self.root / "work", self.root / "dest",
                                  meta, self.root / "icon.png", privacy)

    def test_archive_keeps_the_device_families_of_the_linked_app(self):
        privacy = self.root / "PrivacyInfo.xcprivacy"
        privacy.write_bytes(plistlib.dumps({}))
        (self.root / "icon.png").write_bytes(b"icon")
        picture = "  pixelWidth: 1024\n  pixelHeight: 1024\n  hasAlpha: no\n  format: png\n"
        meta = {"id": "dev.exact.shop", "native": "uuid", "plan": "plan"}

        def package(name, families, archived=None):
            root = self.root / name
            copied, symbols = root / "Shop.app", root / "Shop.dSYM"
            copied.mkdir(parents=True)
            symbols.mkdir()
            (copied / "Shop").write_bytes(b"bin")
            (copied / "Info.plist").write_bytes(plistlib.dumps({
                "CFBundleExecutable": "Shop", "MinimumOSVersion": "17.0", "UIDeviceFamily": families}))
            product = root / "dest/App.xcarchive/Products/Applications/Shop.app"

            def xcodebuild(command, cwd, **_):
                project = plistlib.loads((cwd / "Device.xcodeproj/project.pbxproj").read_bytes())
                setting, = (o["buildSettings"]["TARGETED_DEVICE_FAMILY"] for o in project["objects"].values()
                            if "TARGETED_DEVICE_FAMILY" in o.get("buildSettings", {}))
                info = plistlib.loads((cwd / "App.plist").read_bytes())
                self.assertNotIn("UIDeviceFamily", info)
                worker.shutil.copytree(cwd / "Files", product)
                info["UIDeviceFamily"] = archived or sorted(map(int, setting.split(",")))
                (product / "Info.plist").write_bytes(plistlib.dumps(info))

            with patch("mobile_worker.run", return_value=picture), \
                    patch("mobile_worker.subprocess.run", side_effect=xcodebuild), \
                    patch.object(worker.release, "apple_archive", return_value=("uuid", "plan")):
                worker.package_device(copied, symbols, root / "work", root / "dest", meta,
                                      self.root / "icon.png", privacy)
            return plistlib.loads((product / "Info.plist").read_bytes())

        for name, families, expected in (("phone", [1], [1]), ("tablet", [2], [2]),
                                         ("both", [1, 2], [1, 2]), ("reversed", [2, 1], [1, 2])):
            with self.subTest(name):
                info = package(name, families)
                self.assertEqual(info["UIDeviceFamily"], expected)
                self.assertEqual("UISupportedInterfaceOrientations~ipad" in info, 2 in families)
        with self.assertRaisesRegex(ValueError, r"\[1, 2\].*\[1\]"):
            package("changed", [1], archived=[1, 2])

    def test_watch_app_takes_the_store_identity(self):
        path = self.root / "Watch/Shop.app/Info.plist"
        path.parent.mkdir(parents=True)
        path.write_bytes(plistlib.dumps({"CFBundleIdentifier": "built", "WKApplication": True}))
        worker.identify_watch(self.root, dict(name="Shop", id="dev.exact.shop", version="1.2", build="3"))
        self.assertEqual(plistlib.loads(path.read_bytes()), {
            "CFBundleIdentifier": "dev.exact.shop.watchkitapp",
            "WKCompanionAppBundleIdentifier": "dev.exact.shop", "WKApplication": True,
            "CFBundleName": "Shop", "CFBundleDisplayName": "Shop",
            "CFBundleShortVersionString": "1.2", "CFBundleVersion": "3"})
