# Recipe: Sign in with Apple and Google

On the **web**, list `@exact/sign-in` in `packages` in `app.json`. Put
each client ID under `config["@exact/sign-in"]` and its grant in
`grants`. Load the provider's browser SDK before calling the operation.

| Provider | Grant | Client ID key | SDK global | Contract operation |
| --- | --- | --- | --- | --- |
| Apple | `signin.apple` | `apple.clientId` | `AppleID.auth` | `signInWithApple` |
| Google | `signin.google` | `google.serverClientId` | `google.accounts.id` | `signInWithGoogle` |

Send the operation from a user action with a fresh `nonce` of 16 to 256
bytes. The [credential](../../../../modules/PACKAGES.md#exactsign-in)
contains the provider, user ID and identity token. Have your server check
the token and nonce. The web adapter can report Apple's credential state
for this session.

On **iOS and macOS**, use the same Apple operation and grant in a
standalone app without collections. Set `apple.clientId` to the signed app’s bundle identifier
and sign with a profile that allows Sign in with Apple. The system sheet
returns a single-use `authorizationCode` alongside the token. Send both
to your server and clear the mutation after the exchange.

On **Android**, use the web flow for Apple. For the built-in account
flow, see [OAuth sign-in](oauth.md).
