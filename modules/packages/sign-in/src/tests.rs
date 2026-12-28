use super::*;
use crate::native::{SignInEdge, UnboundSignInEdge};
use exact_module_schema::closure::{
    solve_closure, AppModulePlan, ArtifactKind, ArtifactPlan, EmbedMode, SymbolRef,
};
use std::collections::BTreeMap;

struct TestSignInEdge {
    destroyed: bool,
    revoked_users: BTreeSet<String>,
    apple_user_id: String,
    google_user_id: String,
}

impl Default for TestSignInEdge {
    fn default() -> Self {
        Self {
            destroyed: false,
            revoked_users: BTreeSet::new(),
            apple_user_id: "apple-user-001".into(),
            google_user_id: "google-user-001".into(),
        }
    }
}

impl SignInEdge for TestSignInEdge {
    fn present_apple(
        &mut self,
        _client_id: &str,
        hashed_nonce: &str,
    ) -> Result<SignInAssertion, SignInError> {
        Ok(SignInAssertion {
            provider: SignInProvider::Apple,
            identity_token: "test-apple-oidc-jwt".into(),
            authorization_code: Some("test-apple-code".into()),
            email: Some("address@example.org".into()),
            full_name: Some("Test".into()),
            user_id: self.apple_user_id.clone(),
            hashed_nonce: hashed_nonce.to_string(),
        })
    }

    fn apple_credential_state(&self, user_id: &str) -> AppleCredentialState {
        if self.revoked_users.contains(user_id) {
            AppleCredentialState::Revoked
        } else {
            AppleCredentialState::Authorized
        }
    }

    fn present_google(
        &mut self,
        _client_id: &str,
        hashed_nonce: &str,
    ) -> Result<SignInAssertion, SignInError> {
        Ok(SignInAssertion {
            provider: SignInProvider::Google,
            identity_token: "test-google-oidc-jwt".into(),
            authorization_code: None,
            email: None,
            full_name: None,
            user_id: self.google_user_id.clone(),
            hashed_nonce: hashed_nonce.to_string(),
        })
    }

    fn revoke_user(&mut self, user_id: &str) {
        self.revoked_users.insert(user_id.to_string());
    }

    fn destroy(&mut self) {
        self.destroyed = true;
        self.revoked_users.clear();
    }

    fn is_destroyed(&self) -> bool {
        self.destroyed
    }
}

#[test]
fn apple_and_google_slices_are_closure_scoped_and_verify_nonces() {
    let s = schema();
    s.validate().unwrap();
    let state = s
        .operations
        .iter()
        .find(|op| op.name == "getAppleCredentialState")
        .unwrap();
    assert!(state.errors.iter().any(|name| name == "MissingEntitlement"));

    // App using only Apple slice links zero Google units and requires zero Google grants.
    let mut cfg = BTreeMap::new();
    cfg.insert("apple.clientId".into(), "com.example.signin".into());
    let plan = AppModulePlan {
        app_id: "app.example".into(),
        target: Target::Ios,
        profile: DistributionProfile::AppStore,
        embed_mode: EmbedMode::Standalone,
        selected_providers: BTreeMap::new(),
        config_values: [(PACKAGE_ID.into(), cfg)].into_iter().collect(),
        acknowledged_privileged: BTreeSet::new(),
        artifacts: vec![ArtifactPlan {
            kind: ArtifactKind::MainExecutable,
            id: "main".into(),
            reached_symbols: vec![SymbolRef::Operation {
                package_id: PACKAGE_ID.into(),
                name: "signInWithApple".into(),
            }],
            link_ahead_slices: vec![],
            opted_in_activation_roots: vec![],
        }],
    };
    let resolved = solve_closure(&[&s], &plan).unwrap();
    assert!(resolved
        .linked_slices
        .iter()
        .all(|ls| !ls.link_unit.contains("google")));
    assert!(resolved.grants.contains(&GrantSpec::Capability {
        name: "signin.apple".into()
    }));
    assert!(!resolved.grants.contains(&GrantSpec::Capability {
        name: "signin.google".into()
    }));

    // Nonce SHA-256 verification.
    let mut granted = BTreeSet::new();
    granted.insert("com.example.signin".to_string());
    let hashed = authorize_request(
        SignInProvider::Apple,
        Target::Ios,
        "com.example.signin",
        "fresh-random-nonce-0123456789",
        &granted,
    )
    .unwrap();
    let assertion = SignInAssertion {
        provider: SignInProvider::Apple,
        identity_token: "jwt".into(),
        authorization_code: Some("code".into()),
        email: None,
        full_name: None,
        user_id: "u-1".into(),
        hashed_nonce: hashed,
    };
    verify_assertion_nonce("fresh-random-nonce-0123456789", &assertion).unwrap();
}

#[test]
fn seeded_refuses_ungranted_client_id_wrong_target_and_tampered_nonce() {
    let granted = BTreeSet::new();
    assert!(matches!(
        authorize_request(
            SignInProvider::Google,
            Target::Android,
            "ungranted-client-id",
            "fresh-random-nonce-0123456789",
            &granted,
        ),
        Err(SignInError::ClientIdGrantDenied { .. })
    ));

    let mut apple_granted = BTreeSet::new();
    apple_granted.insert("com.example.signin".to_string());
    assert_eq!(
        authorize_request(
            SignInProvider::Apple,
            Target::Android,
            "com.example.signin",
            "fresh-random-nonce-0123456789",
            &apple_granted,
        ),
        Err(SignInError::UnsupportedOnTarget(Target::Android))
    );

    let assertion = SignInAssertion {
        provider: SignInProvider::Google,
        identity_token: "jwt".into(),
        authorization_code: None,
        email: None,
        full_name: None,
        user_id: "g-1".into(),
        hashed_nonce: "0".repeat(64),
    };
    assert_eq!(
        verify_assertion_nonce("fresh-random-nonce-0123456789", &assertion),
        Err(SignInError::NonceMismatch)
    );
}

#[test]
fn native_sign_in_host_matches_l1_parity_fences_revocation_and_isolates_sessions() {
    use crate::native::SignInNativeHost;
    use exact_module_door::lease::HostCoordinatorRegistry;
    use exact_module_door::{
        Binding, CallOrigin, DoorError, ModuleDoor, PermissionState, SessionGrants,
    };
    use exact_module_doubles::{compare_door_traces, L0Interpreter, L1SessionHost};
    use std::collections::BTreeMap;

    let l0 = L0Interpreter::new(schema());
    assert!(l0.evaluate_operation("signInWithApple").is_ok());
    assert!(l0.evaluate_operation("getAppleCredentialState").is_ok());
    assert!(l0.evaluate_operation("signInWithGoogle").is_ok());

    let make_door = |session_id: u64, target: Target, binding: Binding| {
        let mut grants = SessionGrants::default();
        grants.capabilities.insert("signin.apple".into());
        grants.capabilities.insert("signin.google".into());
        let mut door =
            ModuleDoor::new(session_id, 1, target, vec![schema()], grants, false).unwrap();
        door.bind_package(
            PACKAGE_ID,
            "default",
            binding,
            BTreeSet::from(["apple".into(), "google".into()]),
            true,
            PermissionState::Granted,
        )
        .unwrap();
        door
    };

    // Canonical scenario under Binding::Double (L1SessionHost).
    let mut coords_d = HostCoordinatorRegistry::default();
    let mut door_d = make_door(1, Target::Ios, Binding::Double);
    let mut l1 = L1SessionHost::new(PACKAGE_ID, "default", Binding::Double, SignInReducer);
    l1.call(
        &mut door_d,
        &mut coords_d,
        "signInWithApple",
        BTreeMap::from([("nonce".into(), json!("fresh-apple-nonce-0123456789"))]),
        1,
        CallOrigin::UserGesture,
        true,
        true,
        None,
    )
    .unwrap();
    l1.call(
        &mut door_d,
        &mut coords_d,
        "getAppleCredentialState",
        BTreeMap::from([("userId".into(), json!("apple-user-001"))]),
        1,
        CallOrigin::App,
        false,
        true,
        None,
    )
    .unwrap();
    l1.call(
        &mut door_d,
        &mut coords_d,
        "signInWithGoogle",
        BTreeMap::from([("nonce".into(), json!("fresh-google-nonce-0123456789"))]),
        1,
        CallOrigin::UserGesture,
        true,
        true,
        None,
    )
    .unwrap();
    door_d.destroy(&mut coords_d);

    // Canonical scenario under Binding::Real (SignInNativeHost).
    let granted_ids = BTreeSet::from(["com.exact.notes".into(), "google-srv-1".into()]);
    let mut coords_r = HostCoordinatorRegistry::default();
    let mut door_r = make_door(2, Target::Ios, Binding::Real);
    let mut native = SignInNativeHost::new(
        TestSignInEdge::default(),
        "com.exact.notes",
        "google-srv-1",
        granted_ids.clone(),
    );
    let (apple, state, google) = native
        .run_canonical_scenario(&mut door_r, &mut coords_r)
        .unwrap();
    assert_eq!(apple["provider"], "apple");
    assert_eq!(apple["email"], "address@example.org");
    assert_eq!(apple["fullName"], "Test");
    assert_eq!(apple["authorizationCode"], "test-apple-code");
    assert!(google.get("authorizationCode").is_none());
    assert_eq!(state, "authorized");
    assert_eq!(google["provider"], "google");
    assert!(native.is_destroyed());
    compare_door_traces(door_d.trace(), door_r.trace()).unwrap();

    // Two concurrent sessions stay strictly isolated & revocation fence is per-session.
    let mut coords_a = HostCoordinatorRegistry::default();
    let mut coords_b = HostCoordinatorRegistry::default();
    let mut door_a = make_door(10, Target::Ios, Binding::Real);
    let mut door_b = make_door(11, Target::Ios, Binding::Real);
    let mut host_a = SignInNativeHost::new(
        TestSignInEdge::default(),
        "com.exact.notes",
        "google-srv-1",
        granted_ids.clone(),
    );
    let mut host_b = SignInNativeHost::new(
        TestSignInEdge::default(),
        "com.exact.notes",
        "google-srv-1",
        granted_ids,
    );

    host_a.revoke_credential("apple-user-001");
    assert_eq!(
        host_a
            .get_apple_credential_state(&mut door_a, &mut coords_a, 1, "apple-user-001")
            .unwrap(),
        json!("revoked")
    );
    assert_eq!(
        host_b
            .get_apple_credential_state(&mut door_b, &mut coords_b, 1, "apple-user-001")
            .unwrap(),
        json!("authorized")
    );

    host_a.destroy(&mut door_a, &mut coords_a);
    assert!(matches!(
        host_a.sign_in_with_apple(
            &mut door_a,
            &mut coords_a,
            1,
            true,
            true,
            "fresh-nonce-after-destroy-123"
        ),
        Err(DoorError::SessionDestroyed { session_id: 10 })
    ));
    assert!(host_b
        .sign_in_with_apple(
            &mut door_b,
            &mut coords_b,
            1,
            true,
            true,
            "fresh-nonce-session-b-123456"
        )
        .is_ok());
    host_b.destroy(&mut door_b, &mut coords_b);
}

#[test]
fn seeded_sign_in_refuses_desktop_linux_windows_and_apple_only_closure_excludes_google() {
    use exact_module_door::{Binding, DoorError, ModuleDoor, PermissionState, SessionGrants};

    for desktop in [Target::Linux, Target::Windows] {
        let mut grants = SessionGrants::default();
        grants.capabilities.insert("signin.apple".into());
        let mut door = ModuleDoor::new(40, 1, desktop, vec![schema()], grants, false).unwrap();
        assert!(matches!(
            door.bind_package(
                PACKAGE_ID,
                "default",
                Binding::Real,
                BTreeSet::from(["apple".into()]),
                true,
                PermissionState::Granted,
            ),
            Err(DoorError::ProviderFallbackRefused { .. })
        ));
    }

    // Pay-for-what-you-use (P9): linking only `apple` refuses `signInWithGoogle` as Unlinked.
    use crate::native::SignInNativeHost;
    use exact_module_door::lease::HostCoordinatorRegistry;
    let mut grants = SessionGrants::default();
    grants.capabilities.insert("signin.apple".into());
    grants.capabilities.insert("signin.google".into());
    let mut coords = HostCoordinatorRegistry::default();
    let mut door = ModuleDoor::new(41, 1, Target::Ios, vec![schema()], grants, false).unwrap();
    door.bind_package(
        PACKAGE_ID,
        "default",
        Binding::Real,
        BTreeSet::from(["apple".into()]),
        true,
        PermissionState::Granted,
    )
    .unwrap();
    let mut host = SignInNativeHost::new(
        UnboundSignInEdge::default(),
        "com.exact.notes",
        "google-srv-1",
        BTreeSet::from(["com.exact.notes".into(), "google-srv-1".into()]),
    );
    assert!(matches!(
        host.sign_in_with_google(
            &mut door,
            &mut coords,
            1,
            true,
            true,
            "fresh-google-nonce-0123456789"
        ),
        Err(DoorError::Unlinked { slice, .. }) if slice == "google"
    ));
    // Unbound production edge honestly refuses without fabricating tokens.
    assert!(matches!(
        host.sign_in_with_apple(
            &mut door,
            &mut coords,
            1,
            true,
            true,
            "fresh-apple-nonce-0123456789"
        ),
        Err(DoorError::Custom { code, .. }) if code == "Unavailable"
    ));
}

#[test]
fn google_ios_client_id_is_optional_beside_required_server_client_id() {
    let s = schema();
    let google = s.slice("google").unwrap();
    assert_eq!(
        google.required_config_keys,
        vec![GOOGLE_SERVER_CLIENT_ID_KEY]
    );
    assert!(OPTIONAL_CONFIG_KEYS.contains(&("google", GOOGLE_IOS_CLIENT_ID_KEY)));
    for (slice, key) in OPTIONAL_CONFIG_KEYS {
        let decl = s.slice(slice).unwrap();
        assert!(!decl.required_config_keys.iter().any(|k| k == key));
        assert!(decl.doc.contains(key), "slice {slice} doc names {key}");
    }

    // The closure admits the slice with only the server client id configured.
    let cfg = BTreeMap::from([(
        GOOGLE_SERVER_CLIENT_ID_KEY.to_string(),
        "1234-server.apps.googleusercontent.com".to_string(),
    )]);
    let plan = AppModulePlan {
        app_id: "app.example".into(),
        target: Target::Ios,
        profile: DistributionProfile::AppStore,
        embed_mode: EmbedMode::Standalone,
        selected_providers: BTreeMap::new(),
        config_values: [(PACKAGE_ID.into(), cfg)].into_iter().collect(),
        acknowledged_privileged: BTreeSet::new(),
        artifacts: vec![ArtifactPlan {
            kind: ArtifactKind::MainExecutable,
            id: "main".into(),
            reached_symbols: vec![SymbolRef::Operation {
                package_id: PACKAGE_ID.into(),
                name: "signInWithGoogle".into(),
            }],
            link_ahead_slices: vec![],
            opted_in_activation_roots: vec![],
        }],
    };
    solve_closure(&[&s], &plan).unwrap();
}

/// Builds the Google adapter for macOS with a small driver and runs it: the default bridge
/// presents under the iOS client's reversed-id redirect, holds its presentation context while
/// a web session keeps it only weakly, and a missing or server-only iOS client id is refused
/// as `invalidArgument` on `google.iosClientId`.
#[cfg(target_os = "macos")]
#[test]
#[ignore = "hourly: compiles ExactSignIn.swift with swiftc"]
fn swift_sign_in_checks_apple_credentials_and_google_presentation() {
    use exact_module_schema::codegen::generate_swift6_package;
    use std::path::Path;
    use std::process::Command;

    const DRIVER: &str = r#"
import AppKit
import AuthenticationServices
import ExactModules
import Foundation

final class Sheet: ASAuthorizationController {
  var started: (() -> Void)?
  var stopped: (() -> Void)?
  override func performRequests() { started?() }
  override func cancel() { stopped?() }
}

@main
struct GoogleBridgeDriver {
  static let iosId = "1234-abcdef.apps.googleusercontent.com"
  static let serverId = "1234-server.apps.googleusercontent.com"

  @MainActor
  static func refusedOnIosClientId(_ build: () throws -> ExactGoogleWebAuthBridge) -> Bool {
    do {
      _ = try build()
      return false
    } catch ModuleCallError.invalidArgument(let field, _) {
      return field == "google.iosClientId"
    } catch {
      return false
    }
  }

  @MainActor
  static func callRefusedOnIosClientId(_ session: ExactSignInGoogleSession) async -> Bool {
    let context = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 7, origin: .userGesture,
      userActivation: true, foreground: true)
    let args = ExactSignIn_SignInWithGoogleArgs(nonce: "fresh-google-nonce-0123456789")
    do {
      _ = try await session.signInWithGoogle(context: context, args: args)
      return false
    } catch ModuleCallError.invalidArgument(let field, _) {
      return field == "google.iosClientId"
    } catch {
      return false
    }
  }

  @MainActor
  static func main() async {
    var failures: [String] = []
    for destroy in [false, true] {
      let sheet = Sheet(authorizationRequests: [ASAuthorizationAppleIDProvider().createRequest()])
      let session = ExactSignInSession(appleClientId: "dev.example")
      session.makeController = { requests in
        let request = requests.first as? ASAuthorizationAppleIDRequest
        if request?.requestedScopes != [.fullName, .email] { failures.append("first consent scopes") }
        return sheet
      }
      let call = CallContext(
        sessionId: 1, generation: 1, owner: 1, requestId: 7, origin: .userGesture,
        userActivation: true, foreground: true)
      let args = ExactSignIn_SignInWithAppleArgs(nonce: "0123456789abcdef")
      let (events, signal) = AsyncStream.makeStream(of: Bool.self)
      var returned = false
      let task = Task {
        defer { returned = true; signal.yield(false) }
        _ = try await session.signInWithApple(context: call, args: args)
      }
      await withCheckedContinuation { ready in sheet.started = { ready.resume() } }
      do {
        _ = try await session.signInWithApple(context: call, args: args)
        failures.append("second Apple sheet")
      } catch ModuleCallError.busy {} catch { failures.append("expected busy") }
      sheet.stopped = { signal.yield(true) }
      if destroy { await session.destroy(sessionId: 1) } else { task.cancel() }
      var iterator = events.makeAsyncIterator()
      let ended = await iterator.next() == true
      if !ended || returned { failures.append("controller cancellation order, destroy=\(destroy)") }
      sheet.delegate?.authorizationController?(controller: sheet, didCompleteWithError: ASAuthorizationError(.canceled))
      _ = await task.result
    }
    do {
      let nonce = try ExactSignInSession.hashNonceSha256Hex("0123456789abcdef")
      let payload = Data("{\"nonce\":\"\(nonce)\"}".utf8).base64EncodedString()
      let jwt = "a.\(payload).b"
      let credential = try ExactSignInSession.credential(
        user: "user", token: Data(jwt.utf8), code: Data("code".utf8))
      if credential.email != nil || credential.fullName != nil { failures.append("repeat consent") }
      var name = PersonNameComponents()
      name.givenName = "Test"
      let first = try ExactSignInSession.credential(
        user: "user", token: Data(jwt.utf8), code: Data("code".utf8),
        email: "address@example.org", fullName: name)
      if first.email != "address@example.org" || first.fullName != "Test" {
        failures.append("first consent")
      }
      try ExactSignInSession.verifyJwtNonce(identityToken: credential.identityToken, expectedHashedNonce: nonce)
      if credential.authorizationCode != "code" || credential.userId != "user" ||
        credential.identityToken != jwt || credential.provider != .apple {
        failures.append("Apple credential changed")
      }
      if (try? ExactSignInSession.credential(user: "user", token: Data(jwt.utf8), code: nil)) != nil {
        failures.append("missing Apple authorization code")
      }
      if (try? ExactSignInSession.verifyJwtNonce(identityToken: jwt, expectedHashedNonce: "wrong")) != nil {
        failures.append("wrong Apple nonce")
      }
      let failure = ExactSignInSession.failure
      if failure(ASAuthorizationError(.canceled), 7) != .cancelled(requestId: 7) {
        failures.append("cancellation lost its request")
      }
      for (error, expected) in [
        (ASAuthorizationError(.notHandled) as Error, "AccountUnavailable"),
        (NSError(domain: NSOSStatusErrorDomain, code: Int(errSecMissingEntitlement)), "MissingEntitlement")
      ] {
        guard case .custom(let code, _) = failure(error, 7), code == expected else {
          failures.append("expected \(expected)")
          continue
        }
      }
    } catch { failures.append("Apple credential: \(error)") }
    let window = NSWindow(
      contentRect: .zero, styleMask: [.borderless], backing: .buffered, defer: true)
    do {
      let bridge = try ExactGoogleWebAuthBridge(
        iosClientId: iosId, serverClientId: serverId, anchorProvider: { window })
      if bridge.iosClientId != iosId {
        failures.append("bridge client id \(bridge.iosClientId)")
      }
      if bridge.redirectUri != "com.googleusercontent.apps.1234-abcdef:/oauthredirect" {
        failures.append("redirect \(bridge.redirectUri)")
      }
      weak let held = bridge.presentationContextProvider
      if held == nil {
        failures.append("bridge does not retain its presentation context provider")
      }
      let url = URL(string: ExactGoogleWebAuthBridge.authorizationEndpoint)!
      var webSession: ASWebAuthenticationSession?
      autoreleasepool {
        webSession = bridge.makeWebSession(
          url: url, callbackScheme: "com.googleusercontent.apps.1234-abcdef"
        ) { _, _ in }
      }
      if let webSession {
        if let provider = webSession.presentationContextProvider {
          if provider !== bridge.presentationContextProvider {
            failures.append("web session presents through another provider")
          } else if provider.presentationAnchor(for: webSession) !== window {
            failures.append("presentation anchor is not the injected window")
          }
        } else {
          failures.append("web session lost its presentation context provider")
        }
      }
    } catch {
      failures.append("refused a valid iOS client id: \(error)")
    }

    if !refusedOnIosClientId({ try ExactGoogleWebAuthBridge(iosClientId: "") }) {
      failures.append("missing iOS client id not refused")
    }
    if !refusedOnIosClientId({
      try ExactGoogleWebAuthBridge(iosClientId: serverId, serverClientId: serverId)
    }) {
      failures.append("server client id accepted as the iOS client id")
    }
    if !refusedOnIosClientId({ try ExactGoogleWebAuthBridge(iosClientId: "web-client-id") }) {
      failures.append("non-Google client id accepted")
    }
    if case .success = ExactSignInGoogleSession.defaultBridge(
      iosClientId: nil, serverClientId: serverId, anchorProvider: nil)
    {
      failures.append("default bridge built without an iOS client id")
    }
    if !(await callRefusedOnIosClientId(ExactSignInGoogleSession(googleClientId: serverId))) {
      failures.append("session without an iOS client id did not refuse the call")
    }
    if !(await callRefusedOnIosClientId(
      ExactSignInGoogleSession(googleClientId: serverId, iosClientId: serverId)))
    {
      failures.append("server-only session did not refuse the call")
    }

    if failures.isEmpty {
      print("ok")
    } else {
      print(failures.joined(separator: "\n"))
      exit(1)
    }
  }
}
"#;

    let available = Command::new("xcrun")
        .args(["--find", "swiftc"])
        .output()
        .is_ok_and(|o| o.status.success());
    if !available {
        return;
    }
    let crate_dir = Path::new(env!("CARGO_MANIFEST_DIR"));
    let runtime = crate_dir.join("../../apple-runtime/ExactModules.swift");
    let adapter = crate_dir.join("swift/ExactSignInGoogle.swift");
    let tmp =
        std::env::temp_dir().join(format!("exact-sign-in-google-swift-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&tmp);
    std::fs::create_dir_all(&tmp).unwrap();
    let generated = generate_swift6_package(&schema(), &["apple", "google"], "ExactModules")
        .unwrap()
        .into_iter()
        .map(|file| file.content)
        .collect::<String>();
    std::fs::write(tmp.join("Generated.swift"), &generated).unwrap();
    std::fs::write(tmp.join("Driver.swift"), DRIVER).unwrap();

    let run = |args: &[&std::ffi::OsStr]| {
        let out = Command::new("xcrun")
            .arg("swiftc")
            .args(args)
            .current_dir(&tmp)
            .output()
            .unwrap();
        assert!(
            out.status.success(),
            "swiftc failed:\n{}",
            String::from_utf8_lossy(&out.stderr)
        );
    };
    run(&[
        "-swift-version".as_ref(),
        "6".as_ref(),
        "-parse-as-library".as_ref(),
        "-emit-library".as_ref(),
        "-static".as_ref(),
        "-emit-module".as_ref(),
        "-module-name".as_ref(),
        "ExactModules".as_ref(),
        "-o".as_ref(),
        "libExactModules.a".as_ref(),
        runtime.as_os_str(),
    ]);
    run(&[
        "-swift-version".as_ref(),
        "6".as_ref(),
        "-warnings-as-errors".as_ref(),
        "-parse-as-library".as_ref(),
        "-I".as_ref(),
        ".".as_ref(),
        "-L".as_ref(),
        ".".as_ref(),
        "-lExactModules".as_ref(),
        "-o".as_ref(),
        "driver".as_ref(),
        "Generated.swift".as_ref(),
        adapter.as_os_str(),
        crate_dir.join("swift/ExactSignIn.swift").as_os_str(),
        "Driver.swift".as_ref(),
    ]);
    let out = Command::new(tmp.join("driver")).output().unwrap();
    let _ = std::fs::remove_dir_all(&tmp);
    assert!(
        out.status.success(),
        "Swift sign-in checks failed:\n{}{}",
        String::from_utf8_lossy(&out.stdout),
        String::from_utf8_lossy(&out.stderr)
    );
}
