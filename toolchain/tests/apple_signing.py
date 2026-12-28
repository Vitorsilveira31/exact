"""Apple profiles, Keychain groups and the signed archive. mobile_products.py runs these tests."""
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile
import hashlib
import json
import plistlib
import subprocess
import sys
import tempfile

import mobile_release as release


class AppleSigning:
    def test_store_keychain_groups(self):
        root, meta, bundle, _ = self.unsigned_archive()
        meta["rehearsal"] = False
        archive = root / "App.xcarchive"
        group = "keychain-access-groups"
        identifier = "T.dev.exact.shop"
        base = {"application-identifier": identifier, "com.apple.developer.team-identifier": "T",
                "get-task-allow": False, "beta-reports-active": True}
        provider = {"com.apple.developer.applesignin": ["Default"], "aps-environment": "production"}
        profile = dict(TeamIdentifier=["T"], UUID="U", ExpirationDate=release.datetime.datetime(2099, 1, 1))
        path = self.root / "test.mobileprovision"
        if sys.platform == "darwin":
            source = self.root / "main.c"
            source.write_text("int main(void) { return 0; }")
            release.run("xcrun", "--sdk", "iphoneos", "clang", "-arch", "arm64", "-miphoneos-version-min=17",
                        "-Wl,-no_adhoc_codesign", source, "-o", bundle / "Hello")

        def identity(request):
            return path, profile, release.profile_grants(profile, request), "-", "adhoc"

        def sign(request, expected):
            path.write_bytes(plistlib.dumps(profile))
            with tempfile.TemporaryDirectory() as tmp:
                copy = Path(tmp) / archive.name
                release.shutil.copytree(archive, copy)
                app = copy / bundle.relative_to(archive)
                if expected is None:
                    with self.assertRaisesRegex(ValueError, "Keychain Sharing.*host.ios.keychainGroups"):
                        release.sign_archive(copy, request, self.root)
                    self.assertFalse((app / "embedded.mobileprovision").exists())
                    return
                release.sign_archive(copy, request, self.root)
                binary = app / "Hello"
                # Each signature slot starts with a four-byte magic and a four-byte length.
                xml = release.run("derq", "macho", "-x", "-i", binary, binary=True)[8:]
                der = release.run("derq", "macho", "-i", binary, binary=True)[8:]
                decoded = subprocess.run(["derq", "query", "-x"], input=der, capture_output=True, check=True)
                self.assertEqual(plistlib.loads(xml), expected)
                self.assertEqual(plistlib.loads(decoded.stdout), expected)

        with patch.dict(release.os.environ, dict(EXACT_APPLE_TEAM="T", EXACT_APPLE_PROFILE="U")), \
             patch.object(release, "apple_identity", identity), \
             patch.object(release, "read_profile", return_value=profile):
            config = json.loads((self.app / "app.json").read_bytes())
            own = "$(AppIdentifierPrefix)dev.exact.shop"
            shared = "org.example.signin"
            for linked, extra in ((False, False), (True, False), (True, True)):
                if linked:
                    config["grants"] = ["signin.apple", "notifications.push"]
                    (bundle / "ExactModules.json").write_bytes(release.encode({
                        "grants": [{"kind": "capability", "name": "signin.apple"}]}))
                if extra:
                    config["host"] = {"ios": {"keychainGroups": [shared]}}
                (self.app / "app.json").write_bytes(release.encode(config))
                meta["source"] = release.source_id(self.app)
                requested = [own] if linked else []
                resolved = [identifier] if linked else []
                if extra:
                    requested.append("$(AppIdentifierPrefix)" + shared)
                    resolved.append("T." + shared)
                    for wrong in ([], [own], requested[::-1], requested + ["$(AppIdentifierPrefix)other"]):
                        with self.assertRaisesRegex(ValueError, group):
                            self.preview(root, {**meta, group: wrong})
                request = self.preview(root, {**meta, group: requested})
                expected = {**base, **provider, group: resolved} if linked else base
                for groups, permits in ((["T.*"], True), (None, False), (["T.other", *resolved], True),
                                        (["OTHER.*"], False), ("T.*", False), ([identifier], not extra),
                                        (["T." + shared], False)):
                    with self.subTest(linked=linked, extra=extra, groups=groups):
                        profile["Entitlements"] = {**base, **provider}
                        if groups is not None:
                            profile["Entitlements"][group] = groups
                        if linked and not permits:
                            sign(request, None)
                        elif sys.platform == "darwin" and (linked or groups == ["T.*"]):
                            sign(request, expected)
                        else:
                            self.assertEqual(release.profile_grants(profile, request), expected)

    def test_store_app_groups(self):
        root, meta, _, _ = self.unsigned_archive()
        config = json.loads((self.app / "app.json").read_bytes())
        shared, files = "group.org.example.shared", "group.org.example.files"
        identity = {"application-identifier": "T.dev.exact.shop", "get-task-allow": False,
                    "com.apple.developer.team-identifier": "T"}
        profile = dict(TeamIdentifier=["T"], UUID="U", DeveloperCertificates=[b"leaf"],
                       ExpirationDate=release.datetime.datetime(2099, 1, 1))

        def approve(groups):
            config["host"] = {"ios": {"appGroups": groups}}
            (self.app / "app.json").write_bytes(release.encode(config))
            meta["source"] = release.source_id(self.app)
            return self.preview(root, meta)

        for wrong in (shared, ["org.example.shared"], ["group.*"], [shared, shared], [1]):
            with self.subTest(wrong=wrong), self.assertRaisesRegex(ValueError, "host.ios.appGroups"):
                approve(wrong)
        self.assertNotIn("app_groups", approve([]))
        request = approve([shared, files])

        def run(tool, mode, option, *args, **kwargs):
            if option == "--entitlements":
                return plistlib.dumps(signed)
            if option.startswith("--extract-certificates="):
                Path(option.split("=", 1)[1] + "0").write_bytes(b"leaf")

        with patch.dict(release.os.environ, dict(EXACT_APPLE_TEAM="T", EXACT_APPLE_PROFILE="U",
                                                 EXACT_STORE_CERT_SHA256=release.digest(b"leaf"))), \
             patch.object(release, "run", side_effect=run), \
             patch.object(release, "check_distribution_leaf"), \
             patch.object(release, "read_profile", return_value=profile):
            for allowed in (None, [], [shared], shared + files):
                profile["Entitlements"] = {**identity, release.APP_GROUPS: allowed}
                with self.subTest(allowed=allowed), self.assertRaisesRegex(ValueError, "host.ios.appGroups"):
                    release.profile_grants(profile, request)
            other = "group.org.example.other"
            profile["Entitlements"] = {**identity, release.APP_GROUPS: [other, files, shared]}
            expected = {**identity, release.APP_GROUPS: [shared, files]}
            self.assertEqual(release.profile_grants(profile, request), expected)
            # Only an imported app may carry a group that app.json does not name.
            for product, groups, accepted in (
                    ("ios", [shared, files], True), ("ios", [shared, files, other], False),
                    ("ios", [shared], False), ("ios-archive", [other, shared, files], True),
                    ("ios-archive", [shared], False), ("ios-archive", None, False)):
                signed = dict(identity)
                if groups is not None:
                    signed[release.APP_GROUPS] = groups
                with self.subTest(product=product, groups=groups):
                    if accepted:
                        release.distribution(self.root, {**request, "product": product})
                    else:
                        with self.assertRaisesRegex(ValueError, "appGroups|unexpected entitlement"):
                            release.distribution(self.root, {**request, "product": product})

    def test_store_mail_client(self):
        root, meta, app, info = self.unsigned_archive()
        config = json.loads((self.app / "app.json").read_bytes())
        identity = {"application-identifier": "T.dev.exact.shop", "get-task-allow": False,
                    "com.apple.developer.team-identifier": "T"}
        profile = dict(TeamIdentifier=["T"], UUID="U", DeveloperCertificates=[b"leaf"],
                       ExpirationDate=release.datetime.datetime(2099, 1, 1))

        def approve(value, **ios):
            config["host"] = {"ios": {"mailClient": value, **ios}}
            (self.app / "app.json").write_bytes(release.encode(config))
            meta["source"] = release.source_id(self.app)
            return self.preview(root, meta)

        def run(tool, mode, option, *args, **kwargs):
            if option == "--entitlements":
                return plistlib.dumps(signed)
            if option.startswith("--extract-certificates="):
                Path(option.split("=", 1)[1] + "0").write_bytes(b"leaf")

        with self.assertRaisesRegex(ValueError, "host.ios.mailClient"):
            approve("yes")
        self.assertNotIn("mail_client", approve(False))
        with self.assertRaisesRegex(ValueError, "CFBundleURLTypes.*mailto"):
            approve(True, urlSchemes=["mailto"])
        info["CFBundleURLTypes"] = [{"CFBundleURLSchemes": ["shop"]}, {"CFBundleURLSchemes": ["MailTo"]}]
        (app / "Info.plist").write_bytes(plistlib.dumps(info))
        with self.assertRaisesRegex(ValueError, "host.ios.mailClient.*mailto"):
            approve(True)
        self.assertTrue(approve(True, urlSchemes=["MailTo"])["mail_client"])
        handler = {"protocol": "mailto", "url": "/compose?to=%s"}
        config["protocol_handlers"] = [dict(handler, distribution_only=True)]
        with self.assertRaisesRegex(ValueError, "host.ios.mailClient.*mailto"):
            approve(True)
        config["protocol_handlers"] = [handler]
        request = approve(True, extendedVirtualAddressing=True, increasedMemoryLimit=True)
        with patch.dict(release.os.environ, dict(EXACT_APPLE_TEAM="T", EXACT_APPLE_PROFILE="U",
                                                 EXACT_STORE_CERT_SHA256=release.digest(b"leaf"))), \
             patch.object(release, "run", side_effect=run), \
             patch.object(release, "check_distribution_leaf"), \
             patch.object(release, "read_profile", return_value=profile):
            for product in ("ios", "ios-archive"):
                profile["Entitlements"] = dict(identity)
                with self.assertRaisesRegex(ValueError, "Apple grants on request"):
                    release.profile_grants(profile, {**request, "product": product})
            expected = {**identity, release.MAIL_CLIENT: True,
                        "com.apple.developer.kernel.extended-virtual-addressing": True,
                        "com.apple.developer.kernel.increased-memory-limit": True}
            profile["Entitlements"] = expected
            self.assertEqual(release.profile_grants(profile, request), expected)
            for product in ("ios", "ios-archive"):
                signed = expected
                release.distribution(self.root, {**request, "product": product})
                for key in expected.keys() - identity.keys() - {release.MAIL_CLIENT}:
                    signed = expected.copy()
                    del signed[key]
                    with self.assertRaisesRegex(ValueError, key):
                        release.distribution(self.root, {**request, "product": product})
                signed = identity
                with self.assertRaisesRegex(ValueError, "host.ios.mailClient"):
                    release.distribution(self.root, {**request, "product": product})

    def test_device_memory_entitlements(self):
        root, meta, _, _ = self.unsigned_archive()
        config = json.loads((self.app / "app.json").read_bytes())
        identity = {"application-identifier": "T.dev.exact.shop", "get-task-allow": False,
                    "com.apple.developer.team-identifier": "T"}
        profile = dict(TeamIdentifier=["T"], UUID="U", DeveloperCertificates=[b"leaf"],
                       ExpirationDate=release.datetime.datetime(2099, 1, 1))
        with patch.dict(release.os.environ, dict(EXACT_APPLE_TEAM="T", EXACT_APPLE_PROFILE="U",
                                                 EXACT_STORE_CERT_SHA256=release.digest(b"leaf"))), \
             patch.object(release, "check_distribution_leaf"):
            for field, suffix in (("extendedVirtualAddressing", "extended-virtual-addressing"),
                                  ("increasedMemoryLimit", "increased-memory-limit")):
                key = "com.apple.developer.kernel." + suffix
                config["host"] = {"ios": {field: True}}
                (self.app / "app.json").write_bytes(release.encode(config))
                meta["source"] = release.source_id(self.app)
                request = self.preview(root, meta)
                for allowed in (False, 1, None):
                    profile["Entitlements"] = {**identity, key: allowed}
                    with self.assertRaisesRegex(ValueError, key):
                        release.profile_grants(profile, request)
                profile["Entitlements"] = {**identity, key: True}
                self.assertEqual(release.profile_grants(profile, request), profile["Entitlements"])

    def test_a_passkey_app_is_signed_for_its_domain(self):
        root, meta, app, _ = self.unsigned_archive()
        config = json.loads((self.app / "app.json").read_bytes())
        config.update(grants=["passkeys"], config={"@exact/passkeys": {"passkeys.rpId": "example.org"}})
        own, link = "webcredentials:example.org", "applinks:example.org"
        for linked, declared, expected in ((False, [], None), (True, True, [own]), (True, [link], [link, own]),
                                           (True, [own, link], [own, link])):
            with self.subTest(linked=linked, declared=declared):
                if linked:
                    (app / "ExactModules.json").write_bytes(release.encode({
                        "grants": [{"kind": "capability", "name": "passkeys"}]}))
                config["host"] = {"ios": {"associatedDomains": declared}}
                (self.app / "app.json").write_bytes(release.encode(config))
                meta["source"] = release.source_id(self.app)
                self.assertEqual(self.preview(root, meta).get("associated_domains"), expected)
        for lost in ("grants", "config"):
            (self.app / "app.json").write_bytes(release.encode({k: v for k, v in config.items() if k != lost}))
            meta["source"] = release.source_id(self.app)
            with self.assertRaisesRegex(ValueError, "Approve passkeys"):
                self.preview(root, meta)

    def test_pinned_apple_profile_has_exact_grants_and_one_identity(self):
        _, meta = self.prepared("ios")
        meta["product"] = "ios"
        meta["keychain-access-groups"] = []
        grants = {"application-identifier": "T.dev.exact.shop",
                  "com.apple.developer.team-identifier": "T", "get-task-allow": False}
        future = release.datetime.datetime(2099, 1, 1)
        profile = dict(TeamIdentifier=["T"], Name="Distribution", UUID="U",
                       ExpirationDate=future, Entitlements=grants, DeveloperCertificates=[b"leaf"])
        env = dict(EXACT_APPLE_TEAM="T", EXACT_APPLE_PROFILE="U",
                   EXACT_STORE_CERT_SHA256=release.digest(b"leaf"))
        folder = self.root / "Library/MobileDevice/Provisioning Profiles"
        folder.mkdir(parents=True)
        (folder / "store.mobileprovision").touch()
        selector = hashlib.sha1(b"leaf").hexdigest().upper()
        names = f'  1) {selector} "Apple Distribution: Example (T)"'
        with patch.dict(release.os.environ, env, clear=True), patch.object(Path, "home", return_value=self.root), \
             patch.object(release, "read_profile", return_value=profile), \
             patch.object(release, "run", return_value=names) as run:
            self.assertEqual(release.apple_identity(meta)[2:4], (grants, selector))
            uuid = "11111111-1111-4111-8111-aaaaaaaaaaaa"
            with patch.dict(release.os.environ, {"EXACT_APPLE_PROFILE": uuid}):
                with patch.dict(profile, Name=uuid):
                    with self.assertRaisesRegex(ValueError, "profile"):
                        release.apple_identity(meta)
                    with self.assertRaisesRegex(ValueError, "profile"):
                        release.profile_grants(profile, meta)
                with patch.dict(profile, UUID=uuid.upper()):
                    self.assertEqual(release.apple_identity(meta)[2:4], (grants, selector))
            ios = names.replace("Apple Distribution", "iPhone Distribution")
            run.return_value = ios
            self.assertEqual(release.apple_identity(meta)[2:4], (grants, selector))
            for bad in (ios.replace("iPhone Distribution", "iPhone Developer"),
                        names.replace("Apple Distribution", "Apple Development"),
                        ios.replace(selector, "0" * 40), ios + "\n" + names):
                run.return_value = bad
                with self.assertRaises(ValueError):
                    release.apple_identity(meta)
            run.return_value = names
            for change in (dict(TeamIdentifier=["wrong"]), dict(UUID="wrong"),
                           dict(ProvisionedDevices=[]), dict(ProvisionsAllDevices=True),
                           dict(ExpirationDate=release.datetime.datetime(2000, 1, 1))):
                with self.assertRaises(ValueError):
                    release.profile_grants(dict(profile, **change), meta)
            for key, value in (("get-task-allow", True), ("application-identifier", "T.*")):
                other = dict(profile, Entitlements={**grants, key: value})
                with self.assertRaises(ValueError):
                    release.profile_grants(other, meta)
            push = dict(meta, push=True)
            for env in (None, "development", "production"):
                permissions = {**grants, "aps-environment": env}
                other = dict(profile, Entitlements=permissions)
                self.assertNotIn("aps-environment", release.profile_grants(other, meta))
                if env == "production":
                    self.assertEqual(release.profile_grants(other, push)["aps-environment"], env)
                else:
                    with self.assertRaisesRegex(ValueError, "aps-environment"):
                        release.profile_grants(other, push)
            shared = {**grants, "keychain-access-groups": ["T.shared"]}
            profile["Entitlements"] = shared
            imported = dict(meta, product="ios-archive")
            with patch.object(release.shutil, "which", return_value="installed"):
                self.assertTrue(release.readiness("ios", meta)["ready"])
                requested = {"keychain-access-groups": ["$(AppIdentifierPrefix)dev.exact.shop"]}
                self.assertFalse(release.readiness("ios", {**meta, **requested})["ready"])
                self.assertTrue(release.readiness("ios", imported)["ready"])
                shared["get-task-allow"] = True
                self.assertFalse(release.readiness("ios", imported)["ready"])
            profile["Entitlements"] = grants
            run.return_value = ""
            with self.assertRaisesRegex(ValueError, "private key"):
                release.apple_identity(meta)
            profile["DeveloperCertificates"] = [b"wrong"]
            with self.assertRaisesRegex(ValueError, "SHA256"):
                release.apple_identity(meta)

    def test_import_checks_embedded_profile_and_signed_grants_separately(self):
        meta = dict(product="ios-archive", id="dev.exact.shop")
        grants = {"application-identifier": "T.dev.exact.shop", "keychain-access-groups": ["T.shared"],
                  "com.apple.developer.team-identifier": "T", "get-task-allow": False}
        signed = dict(grants)
        profile = dict(TeamIdentifier=["T"], UUID="U", Name="Store", DeveloperCertificates=[b"leaf"],
                       Entitlements=grants, ExpirationDate=release.datetime.datetime(2099, 1, 1))
        env = dict(EXACT_APPLE_TEAM="T", EXACT_APPLE_PROFILE="U",
                   EXACT_STORE_CERT_SHA256=release.digest(b"leaf"))

        def codesign(tool, mode, option, *args, **kwargs):
            self.assertEqual(tool, "codesign")
            if option == "--entitlements":
                return release.plistlib.dumps(signed)
            if option.startswith("--extract-certificates="):
                Path(option.split("=", 1)[1] + "0").write_bytes(b"leaf")

        with patch.dict(release.os.environ, env, clear=True), \
             patch.object(release, "run", side_effect=codesign), \
             patch.object(release, "check_distribution_leaf"), \
             patch.object(release, "read_profile", return_value=profile):
            release.distribution(self.root, meta)
            key = "com.apple.developer.applesignin"
            group = "keychain-access-groups"
            imported = dict(meta)
            release.approve_keychain({"keychainGroups": ["org.example.signin"]}, imported)
            ordered = ["T.dev.exact.shop", "T.org.example.signin"]
            with patch.dict(grants, {group: ["T.*"]}), patch.dict(signed, {group: ordered}):
                release.distribution(self.root, imported)
                for wrong in (ordered[:1], ordered[::-1], ordered + ["T.other"]):
                    signed[group] = wrong
                    with self.assertRaisesRegex(ValueError, group):
                        release.distribution(self.root, imported)
            request = {group: ["$(AppIdentifierPrefix)dev.exact.shop"]}
            with patch.dict(meta, request, product="ios", apple_sign_in=True), \
                 patch.dict(grants, {key: ["Default"], group: ["T.*"]}), \
                 patch.dict(signed, {group: ["T.dev.exact.shop"]}):
                with self.assertRaisesRegex(ValueError, key):
                    release.distribution(self.root, meta)
                with patch.dict(signed, {key: ["Default"]}):
                    release.distribution(self.root, meta)
                    for field, key in (("healthkit", release.HEALTH),
                                       ("healthkit_background", release.HEALTH_BACKGROUND),
                                       ("private_cloud_compute", release.PRIVATE_CLOUD)):
                        meta[field] = grants[key] = True
                        with self.assertRaisesRegex(ValueError, key + " entitlement"):
                            release.distribution(self.root, meta)
                        signed[key] = True
                        release.distribution(self.root, meta)
                    icloud = {release.ICLOUD_SERVICES: ["CloudDocuments", "CloudKit"], release.ICLOUD_CONTAINERS: ["iCloud.a"],
                              release.ICLOUD_ENVIRONMENT: "Production", release.ICLOUD_UBIQUITY: ["iCloud.a"]}
                    with patch.dict(meta, icloud_container="iCloud.a", icloud_documents="iCloud.a"), patch.dict(grants, icloud), \
                         patch.dict(signed, icloud):
                        release.distribution(self.root, meta)
                        for key, value in ((release.ICLOUD_ENVIRONMENT, "Development"),
                                           (release.ICLOUD_UBIQUITY, ["iCloud.b"])):
                            with patch.dict(signed, {key: value}), self.assertRaisesRegex(ValueError, key):
                                release.distribution(self.root, meta)
                    del signed[group]
                    with self.assertRaisesRegex(ValueError, group):
                        release.distribution(self.root, meta)
            profile["UUID"] = "other"
            with self.assertRaisesRegex(ValueError, "unexpected App Store profile"):
                release.distribution(self.root, meta)
            profile["UUID"] = "U"
            for source in (grants, signed):
                source["get-task-allow"] = True
                with self.assertRaisesRegex(ValueError, "debug grants"):
                    release.distribution(self.root, meta)
                source["get-task-allow"] = False

    def test_distribution_certificate_uses_the_common_name(self):
        for label in ("Apple Distribution", "iPhone Distribution"):
            subject = f"subject=\n    CN={label}: Example (T)\n    OU=T"
            with patch.object(release, "run", return_value=subject):
                release.check_distribution_leaf(self.root / "leaf")
        for subject in ("CN=iPhone Developer: Example (T)\n    O=Apple Distribution: Example",
                        "CN=Apple Development: iPhone Distribution: Example",
                        "CN=Apple Distribution: Example\n    CN=iPhone Developer: Example"):
            with patch.object(release, "run", return_value=subject), self.assertRaises(ValueError):
                release.check_distribution_leaf(self.root / "leaf")

    def test_source_export_rechecks_signed_archive_and_exported_resources(self):
        root, meta, app, info = self.unsigned_archive()
        meta.update(rehearsal=False, icloud_container="iCloud.org.example")
        info.update(NSMicrophoneUsageDescription="Talk during calls.", UIBackgroundModes=["audio", "voip"])
        receipt = release.encode({"grants": [{"kind": "capability", "name": name}
                                             for name in ("device.calls", "media.microphone")]})
        (app / "Info.plist").write_bytes(plistlib.dumps(info))
        (app / "ExactModules.json").write_bytes(receipt)
        resources = {f.name: f.read_bytes() for f in app.iterdir()}
        resources["embedded.mobileprovision"] = resources["_CodeSignature/CodeResources"] = b"signed"
        expected = (meta["native"], meta["plan"])

        def plist(**values):
            return {"Info.plist": plistlib.dumps(dict(info, **values))}

        def export(*argv):
            self.assertEqual(argv[:2], ("xcodebuild", "-exportArchive"))
            options = release.plistlib.loads(argv[-1].read_bytes())
            self.assertEqual(options["signingCertificate"], "pinned")
            self.assertEqual(options["iCloudContainerEnvironment"], "Production")
            self.assertEqual(options["provisioningProfiles"], {meta["id"]: "UUID"})
            dest = argv[argv.index("-exportPath") + 1]
            dest.mkdir()
            with ZipFile(dest / "App.ipa", "w") as z:
                for name, data in {**resources, **changes}.items():
                    if data is not None:
                        z.writestr("Payload/Hello.app/" + name, data)

        env = dict(EXACT_APPLE_TEAM="T", EXACT_STORE_CERT_SHA256="a" * 64,
                   EXACT_APPLE_PROFILE="UUID")
        with patch.dict(release.os.environ, env, clear=True), \
             patch.object(release, "sign_archive", return_value=("pinned", "UUID")), \
             patch.object(release, "apple_archive", return_value=expected) as archive, \
             patch.object(release, "apple_native", return_value=meta["native"]), \
             patch.object(release, "run", side_effect=export) as command:
            archive.side_effect = [expected, ("wrong", expected[1])]
            with self.assertRaisesRegex(ValueError, "signing changed"):
                release.sign_apple(root, meta, self.root, self.root)
            command.assert_not_called()
            archive.side_effect = None
            for label, changes, reason in [
                ("launch", {"launch.exls": b"changed"}, "export changed"),
                ("privacy", {"PrivacyInfo.xcprivacy": plistlib.dumps({"changed": True})}, "export changed"),
                ("purpose", plist(NSMicrophoneUsageDescription="Changed."), "export changed"),
                ("plan", {"hello.plan": b"changed"}, "export changed"),
                ("receipt", {"ExactModules.json": receipt + b" "}, "module receipt"),
                ("missing", {"ExactModules.json": None}, "UIBackgroundModes"),
                ("modes", plist(UIBackgroundModes=["audio"]), "UIBackgroundModes"),
            ]:
                work = self.root / label
                work.mkdir()
                with self.subTest(label=label), self.assertRaisesRegex(ValueError, reason):
                    release.sign_apple(root, meta, work, work)
            changes = {}
            work = self.root / "ok"
            work.mkdir()
            result = release.sign_apple(root, meta, work, work)
            self.assertEqual(result["team"], "T")
            self.assertTrue((work / "signed.xcarchive.zip").is_file())
            imported = self.root / "imported"
            imported.mkdir()
            changed = self.root / "changed"
            changed.mkdir()
            signed = dict(meta, product="ios-archive")
            approved = dict(info, UIBackgroundModes=["audio"])
            (app / "Info.plist").write_bytes(plistlib.dumps(approved))
            selected = (None, {"UUID": "UUID"}, None, "pinned", "iPhone Distribution: Example")
            with patch.object(release, "apple_identity", return_value=selected):
                with self.assertRaisesRegex(ValueError, "export changed.*background modes"):
                    release.sign_apple(root, signed, changed, changed)
                resources["Info.plist"] = plistlib.dumps(approved)
                release.sign_apple(root, signed, imported, imported)
            self.assertFalse((imported / "signed.xcarchive.zip").exists())
