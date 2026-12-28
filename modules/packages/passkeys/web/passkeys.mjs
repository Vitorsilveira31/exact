/*core{*/
const ENDINGS = {
  // A browser does not say whether the person closed the sheet or has no passkey here.
  NotAllowedError: "cancelled",
  AbortError: "cancelled",
  InvalidStateError: "exists",
  NotSupportedError: "unsupported",
  ConstraintError: "unsupported",
  SecurityError: "refused",
  UnknownError: "unknown",
  DataError: "unknown",
  EncodingError: "unknown",
  NetworkError: "unknown",
  NotReadableError: "unknown",
  OperationError: "unknown",
  TimeoutError: "unknown",
};
const failure = (code, message) => Object.assign(Error(message), {code});
const answer = (status, rest) => ({status, credential: null, prf: null, message: null, failure: null, ...rest});
const base64url = bytes => bytes ? btoa(String.fromCharCode(...new Uint8Array(bytes)))
  .replaceAll("+", "-").replaceAll("/", "_").replaceAll("=", "") : null;

/*}else{*//*}core*/
export function implementation({root}) {
  const doc = root.ownerDocument;
  const win = doc.defaultView;
  /*core{*/
  let open = null;
  /*immediate{*/
  // Waiting for this answer after a press could spend the activation that the request needs.
  let immediate = false;
  win.PublicKeyCredential?.getClientCapabilities?.().then(able => { immediate = able.immediateGet === true; }, () => {});
  /*}else{*//*}immediate*/

  async function ceremony(method, parse, args, signal) {
    const {options} = args;
    let wanted, publicKey;
    try {
      const json = JSON.parse(options);
      const prf = json.extensions?.prf;
      if (method === "create" && prf?.evalByCredential) throw Error();
      wanted = prf && (method === "create" || prf.eval || Object.keys(prf.evalByCredential ?? {}).length > 0);
      if (win.PublicKeyCredential?.parseCreationOptionsFromJSON) publicKey = win.PublicKeyCredential[parse](json);
    } catch {
      throw failure("invalidArgument", "Pass the text of the server's WebAuthn options.");
    }
    if (!publicKey) return answer("unsupported");
    if (doc.hidden || win.navigator.userActivation?.isActive === false) throw Error("A press has to start this.");
    if (open) throw failure("busy", "Another passkey request is open.");
    const mine = open = new AbortController();
    const cancel = () => mine.abort();
    signal?.addEventListener("abort", cancel, {once: true});
    let made;
    try {
      if (signal?.aborted) cancel();
      const request = {publicKey, signal: mine.signal};
      /*immediate{*/
      if (method === "get" && args.preferImmediatelyAvailableCredentials === true) {
        // Unsupported dictionary members are silently ignored by browsers.
        if (!immediate) return answer("unsupported");
        request.uiMode = "immediate";
      }
      /*}else{*//*}immediate*/
      if (mine.signal.aborted) throw Error("Cancelled");
      made = await win.navigator.credentials[method](request);
    } catch (error) {
      if (mine.signal.aborted) throw Error("Cancelled");
      const code = error?.name;
      if (code === "SyntaxError" || code === "TypeError") {
        throw failure("invalidArgument", "Check the WebAuthn options.");
      }
      if (typeof code !== "string" || !Object.hasOwn(ENDINGS, code)) return answer("unknown");
      return answer(ENDINGS[code], {failure: {code}});
    } finally {
      signal?.removeEventListener("abort", cancel);
      open = null;
    }
    const credential = made.toJSON();
    const output = made.getClientExtensionResults().prf;
    // The app posts the credential to its server, which must not learn the outputs (WebAuthn 10.1.4).
    const extensions = credential.clientExtensionResults;
    if (extensions?.prf) extensions.prf = {enabled: extensions.prf.enabled};
    return answer("completed", {
      credential: JSON.stringify(credential),
      prf: wanted ? {
        enabled: Boolean(output?.enabled ?? output?.results),
        first: base64url(output?.results?.first),
        second: base64url(output?.results?.second),
      } : null,
    });
  }

  /*}else{*//*}core*/
  return {
    /*details{*/
    async signalCurrentUserDetails({rpId, userId, name, displayName}) {
      const client = win.PublicKeyCredential;
      if (!client?.signalCurrentUserDetails || displayName == null) return {status: "unknown"};
      try {
        await client.signalCurrentUserDetails({rpId, userId, name, displayName});
        return {status: "submitted"};
      } catch {
        return {status: "refused"};
      }
    },
    /*}else{*//*}details*/
    /*capabilities{*/
    async getClientCapabilities() {
      const client = win.PublicKeyCredential;
      let available;
      try {
        available = (await client?.getClientCapabilities?.())?.userVerifyingPlatformAuthenticator;
      } catch {
        // The older probe may still be available.
      }
      if (typeof available !== "boolean") {
        try {
          available = await client?.isUserVerifyingPlatformAuthenticatorAvailable?.();
        } catch {
          available = null;
        }
      }
      return {
        deviceSecure: null,
        providerConfigured: null,
        preparationError: null,
        userVerifyingPlatformAuthenticator: typeof available === "boolean" ? available : null,
      };
    },
    /*}else{*//*}capabilities*/
    /*support{*/
    isSupported: async () => Boolean(win.PublicKeyCredential?.parseCreationOptionsFromJSON),
    /*}else{*//*}support*/
    /*core{*/
    create: (args, signal) => ceremony("create", "parseCreationOptionsFromJSON", args, signal),
    get: (args, signal) => ceremony("get", "parseRequestOptionsFromJSON", args, signal),
    destroy: () => open?.abort(),
    /*}else{*//*}core*/
  };
}
