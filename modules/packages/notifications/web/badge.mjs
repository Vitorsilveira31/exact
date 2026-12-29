// The number on the icon of an installed web app: https://www.w3.org/TR/badging/

async function write(name, ...count) {
  if (!navigator[name]) {
    // A statement in Contract cannot handle a failure, so a browser without badges logs none for it.
    throw Object.assign(Error("Unavailable: This browser shows no badge on an app's icon"), {code: "Unavailable", quiet: true});
  }
  try {
    await navigator[name](...count);
  } catch (error) {
    if (error.name !== "NotAllowedError") throw error;
    throw Object.assign(Error(`PermissionDenied: ${error.message}`), {code: "PermissionDenied"});
  }
}

export const implementation = () => ({
  setAppBadge: async ({count}) => {
    // The browser would round a fraction, and other hosts refuse one.
    if (!Number.isInteger(count) || count < 0 || count > 0x7fffffff) {
      throw Object.assign(Error("invalidArgument: count is a whole number from 0 to 2147483647"), {code: "invalidArgument"});
    }
    await write("setAppBadge", count);
  },
  clearAppBadge: () => write("clearAppBadge"),
});
