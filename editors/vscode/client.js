'use strict';
const { spawn } = require('node:child_process');

const RESTARTS = 3;
/** How each header field of the protocol begins. */
const HEADER = 'content-';

function parse(text) {
  try {
    return JSON.parse(text);
  } catch {
    return null;
  }
}

/**
 * An `exact lsp` process and the documents open in it. A server that dies is
 * started again with the same documents, at most three times.
 *
 * `events` has `diagnostics(params)`, `log(text)`, `missing()` when there is no
 * such program, `foreign()` when the program is no language server, and
 * `failed()` when the server has died too often.
 */
class Client {
  constructor(command, { cwd, hosts, events }) {
    Object.assign(this, { command, cwd, hosts, events });
    this.documents = new Map();
    this.restarts = 0;
  }

  start() {
    const server = spawn(this.command, ['lsp'], { cwd: this.cwd, windowsHide: true });
    this.server = server;
    this.pending = new Map();
    this.id = 0;
    server.stdout.on('data', this.reader());
    server.stderr.setEncoding('utf8').on('data', (text) => this.events.log(text));
    // A write to a server that has just died fails here. `close` reports the death.
    server.stdin.on('error', () => {});
    server.on('error', (error) => { this.error = error; });
    this.closed = new Promise((resolve) => {
      server.on('close', (code, signal) => { this.end(code ?? signal); resolve(); });
    });
    this.ready = this.send('initialize', {
      processId: process.pid,
      rootUri: null,
      capabilities: {},
      initializationOptions: { hosts: this.hosts },
    }).then(() => {
      this.write({ method: 'initialized', params: {} });
      for (const document of this.documents.values()) this.opened(document);
      this.initialized = true;
    });
    this.ready.catch((error) => this.events.log(`${error.message}\n`));
  }

  end(status) {
    this.initialized = false;
    for (const { reject } of this.pending.values()) reject(new Error('exact lsp stopped'));
    this.pending.clear();
    if (this.stopping) return;
    if (this.error) {
      this.events.log(`${this.error.message}\n`);
      this.events.missing();
      return;
    }
    this.events.log(`exact lsp stopped (${status}).\n`);
    if (this.restarts === RESTARTS) this.events.failed();
    else {
      this.restarts += 1;
      this.start();
    }
  }

  /** Splits the server's output into messages (LSP 3.17, Base Protocol). */
  reader() {
    let bytes = Buffer.alloc(0);
    return (chunk) => {
      bytes = Buffer.concat([bytes, chunk]);
      for (;;) {
        const start = bytes.toString('latin1', 0, HEADER.length).toLowerCase();
        if (!HEADER.startsWith(start)) return this.refuse(bytes);
        const head = bytes.indexOf('\r\n\r\n');
        if (head < 0) return;
        const length = /^Content-Length: *(\d+)/im.exec(bytes.toString('latin1', 0, head));
        if (!length) return this.refuse(bytes);
        const end = head + 4 + Number(length[1]);
        if (bytes.length < end) return;
        const message = parse(bytes.toString('utf8', head + 4, end));
        if (!message) return this.refuse(bytes);
        bytes = bytes.subarray(end);
        this.receive(message);
      }
    };
  }

  /** Stops a program that answers with something other than messages. */
  refuse(bytes) {
    if (this.stopping) return;
    this.stopping = true;
    this.server.kill();
    this.events.log(`${bytes.toString()}\n`);
    this.events.foreign();
  }

  receive({ id, method, params, result, error }) {
    if (method === 'textDocument/publishDiagnostics') this.events.diagnostics(params);
    const request = this.pending.get(id);
    this.pending.delete(id);
    if (error) request?.reject(new Error(error.message));
    else request?.resolve(result);
  }

  write(message) {
    const body = JSON.stringify({ jsonrpc: '2.0', ...message });
    this.server.stdin.write(`Content-Length: ${Buffer.byteLength(body)}\r\n\r\n${body}`);
  }

  send(method, params) {
    const id = ++this.id;
    return new Promise((resolve, reject) => {
      this.pending.set(id, { resolve, reject });
      this.write({ id, method, params });
    });
  }

  /** The server's answer, or null when it has none, has stopped or the document has changed. */
  async request(method, params) {
    try {
      await this.ready;
      return await this.send(method, params);
    } catch (error) {
      if (!this.stopping) this.events.log(`${method}: ${error.message}\n`);
      return null;
    }
  }

  opened({ uri, version, text }) {
    this.write({
      method: 'textDocument/didOpen',
      params: { textDocument: { uri, languageId: 'contract', version, text } },
    });
  }

  open(uri, version, text) {
    const document = { uri, version, text };
    this.documents.set(uri, document);
    if (this.initialized) this.opened(document);
  }

  change(uri, version, text) {
    this.documents.set(uri, { uri, version, text });
    if (!this.initialized) return;
    this.write({
      method: 'textDocument/didChange',
      params: { textDocument: { uri, version }, contentChanges: [{ text }] },
    });
  }

  close(uri) {
    this.documents.delete(uri);
    if (this.initialized) this.write({ method: 'textDocument/didClose', params: { textDocument: { uri } } });
  }

  stop() {
    this.stopping = true;
    this.send('shutdown').catch(() => {});
    this.write({ method: 'exit' });
    const timer = setTimeout(() => this.server.kill(), 2000);
    return this.closed.then(() => clearTimeout(timer));
  }
}

module.exports = { Client };
