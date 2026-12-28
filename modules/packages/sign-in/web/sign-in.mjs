// Combined Web entrypoint for `@exact/sign-in` composing the standalone P9 `apple.mjs`
// and `google.mjs` slices (LLP 1209.003 D1 row 3, LLP 1172.008 E2/E3/E7/E12).
// Single-slice apps import `./apple.mjs` or `./google.mjs` directly so unused provider
// code is never loaded (P9).

import { createAppleSignInSession, hashNonceSha256Hex, decodeJwtPayload } from "./apple.mjs";
import { createGoogleSignInSession } from "./google.mjs";

export const PACKAGE_ID = "@exact/sign-in";
export { hashNonceSha256Hex, decodeJwtPayload, createAppleSignInSession, createGoogleSignInSession };

function makeError(code, message) {
  const err = new Error(message);
  err.code = code;
  return err;
}

/**
 * Creates a combined session-scoped `@exact/sign-in` web host adapter delegating to
 * both `apple` and `google` slices with shared single-sheet concurrency exclusion.
 */
export function createSignInSession(context = {}) {
  const apple = createAppleSignInSession(context);
  const google = createGoogleSignInSession(context);
  let destroyed = false;
  // The call that shows a provider's sheet.
  let active = null;

  function ensureAlive() {
    if (destroyed) {
      throw makeError("SESSION_DESTROYED", `${PACKAGE_ID} session is destroyed`);
    }
  }

  async function alone(provider, signIn, opts, signal) {
    ensureAlive();
    if (signal?.aborted) throw makeError("Cancelled", `${provider} sign-in was cancelled`);
    if (active !== null) {
      throw makeError("Busy", `${active.provider} sign-in sheet already active`);
    }
    const mine = (active = { provider });
    const leave = () => {
      if (active === mine) active = null;
    };
    signal?.addEventListener("abort", leave, { once: true });
    try {
      return await signIn(opts, signal);
    } finally {
      signal?.removeEventListener("abort", leave);
      leave();
    }
  }

  return {
    packageId: PACKAGE_ID,

    signInWithApple: (opts, signal) => alone("apple", apple.signInWithApple, opts, signal),

    signInWithGoogle: (opts, signal) => alone("google", google.signInWithGoogle, opts, signal),

    async getAppleCredentialState(args) {
      ensureAlive();
      return apple.getAppleCredentialState(args);
    },

    revokeCredential(userId) {
      ensureAlive();
      apple.revokeCredential(userId);
    },

    destroy() {
      destroyed = true;
      active = null;
      apple.destroy();
      google.destroy();
    },

    dispose() {
      this.destroy();
    },

    isDestroyed() {
      return destroyed;
    },
  };
}

/** Web host module-loader entrypoint (`host/web-js/modules.js`). */
export function implementation(context = {}) {
  return createSignInSession(context);
}
