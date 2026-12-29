declare module "exact:http" {
  /** Sends a stored file or a half-open byte range through the browser. */
  export function fetch(url: string, options: {
    method: string;
    headers?: Record<string, string>;
    exactBodyFrom: string | { path: string; start?: number; end?: number };
  }): Promise<Response>;
}
