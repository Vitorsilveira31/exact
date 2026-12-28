'use strict';
const { existsSync } = require('node:fs');
const { join } = require('node:path');
const { Client } = require('./client.js');

const LANGUAGE = 'contract';
const SELECTOR = { language: LANGUAGE, scheme: 'file' };
const INSTALL = 'https://exact.expo.dev/docs/start.md';

let client;

function activate(context, vscode = require('vscode')) {
  const { languages, window, workspace } = vscode;
  const output = window.createOutputChannel('Exact Contract');
  const diagnostics = languages.createDiagnosticCollection(LANGUAGE);
  context.subscriptions.push(output, diagnostics);

  const position = ({ line, character }) => ({ line, character });
  const range = ({ start, end }) =>
    new vscode.Range(start.line, start.character, end.line, end.character);
  const location = (from) => new vscode.Location(vscode.Uri.parse(from.uri), range(from.range));
  const textEdit = (from) => new vscode.TextEdit(range(from.range), from.newText);
  const workspaceEdit = ({ changes }) => {
    const edit = new vscode.WorkspaceEdit();
    for (const [uri, edits] of Object.entries(changes)) {
      edit.set(vscode.Uri.parse(uri), edits.map(textEdit));
    }
    return edit;
  };
  const publish = ({ uri, diagnostics: found }) => diagnostics.set(vscode.Uri.parse(uri), found.map((from) => {
    // LSP counts severities and kinds from 1, the editor from 0.
    const diagnostic = new vscode.Diagnostic(range(from.range), from.message, from.severity - 1);
    diagnostic.code = from.code;
    diagnostic.source = from.source;
    return diagnostic;
  }));

  const tell = async (message, action, act) => {
    if (await window.showErrorMessage(message, action) === action) act();
  };

  const command = () => {
    const configured = workspace.getConfiguration('exactContract').get('command');
    if (configured) return configured;
    const name = process.platform === 'win32' ? 'exact.exe' : 'exact';
    const built = (workspace.workspaceFolders ?? [])
      .map((folder) => join(folder.uri.fsPath, 'target', 'debug', name));
    return built.find(existsSync) ?? 'exact';
  };

  const ours = (document) => document.languageId === LANGUAGE && document.uri.scheme === 'file';
  // The server reads design tokens from open Forma files.
  const sent = (document) => ours(document)
    || (document.uri.scheme === 'file' && document.uri.toString().endsWith('.forma'));
  const args = (document) => [document.uri.toString(), document.version, document.getText()];

  // Every program the extension runs is one the workspace or its settings can choose.
  const start = () => {
    if (client || !workspace.isTrusted) return;
    const program = command();
    const own = client = new Client(program, {
      cwd: workspace.workspaceFolders?.[0]?.uri.fsPath,
      hosts: workspace.getConfiguration('exactContract').get('hosts'),
      events: {
        log: (text) => output.append(text),
        diagnostics: (params) => { if (client === own) publish(params); },
        missing: () => tell(`Install exact to see errors and completion in Contract files, then reload the window. "${program}" did not start.`,
          'How to install', () => vscode.env.openExternal(vscode.Uri.parse(INSTALL))),
        foreign: () => tell(`"${program}" is not an Exact language server. Correct exactContract.command, or install exact.`,
          'Show messages', () => output.show()),
        failed: () => {
          diagnostics.clear();
          tell('exact lsp stopped too often. Reload the window to start it again.', 'Show messages', () => output.show());
        },
      },
    });
    output.appendLine(`Starting ${program} lsp`);
    client.start();
    for (const document of workspace.textDocuments) if (sent(document)) client.open(...args(document));
  };

  // Restarts run one after another, so that none clears what the next server found.
  let restarted = Promise.resolve();
  const restart = () => restarted = restarted.catch(() => {}).then(async () => {
    await deactivate();
    diagnostics.clear();
    start();
  });

  const provide = (method, convert) => async (document, at, extra) => {
    const params = { textDocument: { uri: document.uri.toString() }, ...extra };
    if (at) params.position = position(at);
    const result = await client?.request(`textDocument/${method}`, params);
    return result ? convert(result) : null;
  };
  const query = {
    hover: provide('hover', ({ contents }) => new vscode.Hover(new vscode.MarkdownString().appendText(contents.value))),
    definition: provide('definition', location),
    references: provide('references', (list) => list.map(location)),
    rename: provide('rename', workspaceEdit),
    format: provide('formatting', (list) => list.map(textEdit)),
    symbols: provide('documentSymbol', (list) => list.map((from) =>
      new vscode.SymbolInformation(from.name, from.kind - 1, '', location(from.location)))),
    completion: provide('completion', (list) => list.map((from) => {
      const item = new vscode.CompletionItem(from.label, from.kind - 1);
      item.insertText = from.textEdit.newText;
      item.range = range(from.textEdit.range);
      return item;
    })),
    signature: provide('signatureHelp', (from) => {
      const help = new vscode.SignatureHelp();
      help.activeSignature = from.activeSignature;
      // The editor reads a missing index as the first parameter.
      help.activeParameter = from.activeParameter ?? -1;
      help.signatures = from.signatures.map(({ label, parameters }) => {
        const signature = new vscode.SignatureInformation(label);
        signature.parameters = parameters.map((p) => new vscode.ParameterInformation(p.label));
        return signature;
      });
      return help;
    }),
    fixes: provide('codeAction', (list) => list.map((from) => {
      const action = new vscode.CodeAction(from.title, vscode.CodeActionKind.QuickFix);
      action.edit = workspaceEdit(from.edit);
      return action;
    })),
  };

  context.subscriptions.push(
    languages.registerHoverProvider(SELECTOR, { provideHover: (d, at) => query.hover(d, at) }),
    languages.registerDefinitionProvider(SELECTOR, { provideDefinition: (d, at) => query.definition(d, at) }),
    languages.registerReferenceProvider(SELECTOR, {
      provideReferences: (d, at, { includeDeclaration }) => query.references(d, at, { context: { includeDeclaration } }),
    }),
    languages.registerRenameProvider(SELECTOR, { provideRenameEdits: (d, at, newName) => query.rename(d, at, { newName }) }),
    languages.registerDocumentFormattingEditProvider(SELECTOR, { provideDocumentFormattingEdits: (d) => query.format(d) }),
    languages.registerDocumentSymbolProvider(SELECTOR, { provideDocumentSymbols: (d) => query.symbols(d) }),
    languages.registerCompletionItemProvider(SELECTOR, { provideCompletionItems: (d, at) => query.completion(d, at) }, '.', '=', '"'),
    languages.registerSignatureHelpProvider(SELECTOR, { provideSignatureHelp: (d, at) => query.signature(d, at) }, '(', ',', '='),
    languages.registerCodeActionsProvider(SELECTOR, {
      provideCodeActions: (d, { start: from, end }) =>
        query.fixes(d, null, { range: { start: position(from), end: position(end) } }),
    }, { providedCodeActionKinds: [vscode.CodeActionKind.QuickFix] }),
    workspace.onDidOpenTextDocument((d) => { if (sent(d)) client?.open(...args(d)); }),
    workspace.onDidChangeTextDocument(({ document: d }) => { if (sent(d)) client?.change(...args(d)); }),
    workspace.onDidCloseTextDocument((d) => { if (sent(d)) client?.close(d.uri.toString()); }),
    workspace.onDidGrantWorkspaceTrust(restart),
    workspace.onDidChangeConfiguration((change) => change.affectsConfiguration('exactContract') ? restart() : undefined),
  );
  start();
}

async function deactivate() {
  const last = client;
  client = undefined;
  await last?.stop();
}

module.exports = { activate, deactivate };
