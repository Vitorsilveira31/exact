import { write } from "exact:secrets"

export const grants = "secret.keep session"

export async function signIn(): Promise<boolean> {
  await write("session", "nurse-7")
  return true
}
