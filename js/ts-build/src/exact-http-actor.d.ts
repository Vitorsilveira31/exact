declare module "exact:http" {
  /** The actor returns a promise. A one-shot mutation outside the actor returns synchronously. */
  export function fetch(url: string, options: RequestOptions): Promise<Response> | Response;
}
