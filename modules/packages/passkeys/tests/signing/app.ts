export function prepare(challenge: string): { options: string } {
  return { options: challenge ? JSON.stringify({ challenge, rpId: "example.org" }) : "" };
}

export function readAssertion(credential: string): { keyId: string; credential: string } {
  return { keyId: JSON.parse(credential).id, credential };
}
