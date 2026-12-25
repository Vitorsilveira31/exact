declare module "exact:http" {
  /** Sends one request and returns the response text. Refused outside a declared operation or a granted origin. */
  export function fetch(url: string, method?: string, body?: string): string;
  /** Sends one request with headers and a binary body, and returns the status, headers and body bytes. */
  export function fetch(url: string, options: RequestOptions): Response;
}
