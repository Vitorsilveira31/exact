import { runInNewContext } from "node:vm";
import { expect, test } from "bun:test";
import { implementation } from "./passkeys.mjs";

function probe(PublicKeyCredential) {
  const root = {ownerDocument: {defaultView: {PublicKeyCredential}}};
  return implementation({root}).getClientCapabilities();
}

test("an explicit false survives a conflicting legacy probe", async () => {
  expect(await probe({
    getClientCapabilities: async () => ({userVerifyingPlatformAuthenticator: false}),
    isUserVerifyingPlatformAuthenticatorAvailable: async () => true,
  })).toEqual({deviceSecure: null, preparationError: null, providerConfigured: null, userVerifyingPlatformAuthenticator: false});
});

test("older browsers can report the authenticator independently", async () => {
  for (const getClientCapabilities of [undefined, async () => ({}), async () => { throw Error(); }]) {
    const answer = await probe({getClientCapabilities, isUserVerifyingPlatformAuthenticatorAvailable: async () => true});
    expect(answer.userVerifyingPlatformAuthenticator).toBe(true);
  }
});

test("an absent or refused probe leaves every fact unknown", async () => {
  for (const client of [undefined, {isUserVerifyingPlatformAuthenticatorAvailable: async () => { throw Error(); }}]) {
    expect(await probe(client)).toEqual({deviceSecure: null, preparationError: null, providerConfigured: null, userVerifyingPlatformAuthenticator: null});
  }
});

const details = {rpId: "example.org", userId: "AQID", name: "new-login", displayName: "New name"};

function update(client, args = details) {
  const root = {ownerDocument: {defaultView: {PublicKeyCredential: client}}};
  return implementation({root}).signalCurrentUserDetails(args);
}

test("signal both names without a sheet or a claim that the account changed", async () => {
  const sent = [];
  const client = {async signalCurrentUserDetails(request) { sent.push(request); }};
  expect(await update(client)).toEqual({status: "submitted"});
  expect(await update(client, {...details, displayName: null})).toEqual({status: "unknown"});
  expect(sent).toEqual([details]);
});

test("a missing signal API and a rejected signal are different", async () => {
  expect(await update({})).toEqual({status: "unknown"});
  expect(await update({async signalCurrentUserDetails() { throw Error(details.name); }}))
    .toEqual({status: "refused"});
});

function login(capabilities) {
  const asked = [];
  const win = {
    PublicKeyCredential: {
      parseCreationOptionsFromJSON: JSON.parse,
      parseRequestOptionsFromJSON: json => json,
      getClientCapabilities: capabilities,
    },
    navigator: {credentials: {async get(request) {
      asked.push(request);
      throw new DOMException("Private", "NotAllowedError");
    }}},
  };
  const api = implementation({root: {ownerDocument: {defaultView: win}}});
  return {asked, get: preferImmediatelyAvailableCredentials =>
    api.get({options: "{}", preferImmediatelyAvailableCredentials})};
}

test("only an explicit preference asks for immediate UI", async () => {
  let probes = 0;
  const {asked, get} = login(async () => { probes++; return {immediateGet: true}; });
  await 0;
  await get();
  await get(false);
  await get(true);
  expect(probes).toBe(1);
  expect(asked.map(r => r.uiMode)).toEqual([undefined, undefined, "immediate"]);
});

test("a pending capability never delays a press", async () => {
  const {asked, get} = login(() => new Promise(() => {}));
  expect((await get(true)).status).toBe("unsupported");
  expect(asked).toEqual([]);
});

test("an unavailable immediate request never opens an ordinary sheet", async () => {
  for (const probe of [undefined, async () => ({immediateGet: false}), async () => { throw Error(); }]) {
    const {asked, get} = login(probe);
    await 0;
    expect((await get(true)).status).toBe("unsupported");
    expect(asked).toEqual([]);
  }
});

function rejecting(error) {
  const reject = async () => { throw error; };
  const win = {
    PublicKeyCredential: {parseCreationOptionsFromJSON: x => x, parseRequestOptionsFromJSON: x => x},
    navigator: {credentials: {create: reject, get: reject}},
  };
  return implementation({root: {ownerDocument: {defaultView: win}}});
}

for (const error of [new DOMException("private", "SyntaxError"), runInNewContext("new TypeError()")]) {
  test(error.name + " from the browser rejects invalid options", async () => {
    const api = rejecting(error);
    for (const method of ["create", "get"]) {
      await expect(api[method]({options: "{}"})).rejects.toMatchObject({code: "invalidArgument"});
    }
  });
}

for (const [name, status] of Object.entries({
  NotAllowedError: "cancelled", AbortError: "cancelled", InvalidStateError: "exists",
  NotSupportedError: "unsupported", ConstraintError: "unsupported", SecurityError: "refused",
  UnknownError: "unknown", NotReadableError: "unknown", TimeoutError: "unknown",
})) {
  test(name + " preserves only the browser's code", async () => {
    const api = rejecting(new DOMException("private", name));
    for (const method of ["create", "get"]) {
      expect(await api[method]({options: "{}"})).toEqual({
        status, failure: {code: name}, credential: null, prf: null, message: null,
      });
    }
  });
}

test("a custom exception name cannot put an identifier into a failure", async () => {
  const win = {
    PublicKeyCredential: {parseCreationOptionsFromJSON: x => x},
    navigator: {credentials: {async create() { throw new DOMException(details.name, details.userId); }}},
  };
  const api = implementation({root: {ownerDocument: {defaultView: win}}});
  expect(await api.create({options: "{}"})).toEqual({
    status: "unknown", failure: null, credential: null, prf: null, message: null,
  });
});
