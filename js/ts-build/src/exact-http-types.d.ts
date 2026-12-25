declare module "exact:http" {
  export interface RequestOptions {
    method?: string;
    /** A header the transport sets itself, such as `host` or `content-length`, is refused. */
    headers?: Record<string, string>;
    body?: string | ArrayBuffer | ArrayBufferView;
  }
  export interface Response {
    readonly status: number;
    /** Lowercase names map to the values reported by the transport, joined with `, `. */
    readonly headers: Readonly<Record<string, string | undefined>>;
    /** The whole body, held in the call's heap. */
    readonly body: ArrayBuffer;
  }
}
