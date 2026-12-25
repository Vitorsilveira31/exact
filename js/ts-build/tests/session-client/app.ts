import { fetch } from "exact:http"

export const grants = "net.fetch https://api.example.test"
let refresh: Promise<number> | undefined

async function rotate() {
  const reply = await fetch("https://api.example.test/session", {method: "POST"})
  return reply.status
}

export function session(): Promise<number> {
  if (!refresh) refresh = rotate().finally(() => { refresh = undefined })
  return refresh
}
