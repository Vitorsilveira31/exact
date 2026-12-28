# Edit Contract with a language server

Install the extension for [VS Code](#vs-code) or [Zed](#zed), or add a few lines to the settings of [Neovim](#neovim) or [Helix](#helix). Another editor can run `exact lsp` over standard input and output. Check that `exact help lsp` works in the editor's terminal. If the editor cannot find `exact`, use the full path to the executable.

Open a `.contract` file. The server checks the nearest `app.contract` with your unsaved changes, including files named by `use` and `members`. Closing a buffer restores the saved version.

A file that the app does not use, such as `app.test.contract`, a widget's entry or a new component, gets the language checks on its own. Errors that depend on the app, such as an unknown design token, appear after you add its `use` line. Outside an app the server checks each file alone.

Hover over a tag, attribute or style property to see its type or accepted values. Hover over a component to see its props, or over a prop, state or record type to see its checked type.

Inside a standard function, a compiler intrinsic such as `path`, your own `fn` or a component call, ask for signature help. The editor highlights the current argument even before you type the closing parenthesis. Try `formatNumber(42, ` or a named prop such as `Row(title=`.

Try **Go to Definition** on a state read, then **Find References**. Definitions also work across files for components, props, styles and record types. They also work for design tokens from the app's Forma file, its inline `theme` and its packages. In `border="1px solid tone.brand"`, hover over `tone.brand` to see its kind and value, or go to its declaration. If the editor also sends its open `.forma` files to the server, as the VS Code extension does, you see values that you have not saved yet. Errors follow unsaved edits to the app's own Forma file, but use the saved Forma files of its packages.

You can also list document symbols, rename a symbol, format the file or apply a quick fix from `exact fix`. While a file has a syntax error, navigation can use its last parseable text. Repair the error before renaming. In a file that the app does not use, you can rename only the names it declares.

Ask for completion on an indented line in `view:` to see tags and components, including local names from `use`. After `button "Save" `, try `press`. The list skips attributes already on the element, even if another line in the view is unfinished. Type `disabled=` for boolean values or `user.` in an expression for the fields of a record named `user`.

In a `style` block, try `border-r` for `border-radius`. At a property value, the server suggests keywords and compatible tokens from the same places as hover. Completion covers common attributes and values. Use `exact check` to verify the result for your target.

In `app.test.contract`, try completion after `tap "` or `expect text "` for the app's literal `testId` values. After `expect state `, the list contains state, derive and resource names from the root component.

## VS Code

The [extension](https://github.com/expo/exact/tree/main/editors/vscode) colours Contract files and runs the language server. It needs VS Code 1.85 or later. Install it from your clone of Exact.

1. Open the Command Palette and run **Developer: Install Extension from Location...**.
2. Choose the `editors/vscode` folder of the clone.
3. Open a `.contract` file and trust the workspace when VS Code asks. Until then you get colours only, and the extension runs no program.

The extension runs `target/debug/exact` in the workspace if you have built it there, then `exact` on your `PATH`. To run another copy, or to check your target platforms, change these settings.

```json
{
  "exactContract.command": "/path/to/exact",
  "exactContract.hosts": ["web", "ios"]
}
```

To see the server's messages, open the **Output** panel and choose **Exact Contract**.

## Zed

The [extension](https://github.com/expo/exact/tree/main/editors/zed) colours Contract files and runs `exact` from your `PATH`. Zed builds it on your computer, so add the WebAssembly target once. In your clone of Exact, run this command.

```sh
rustup target add wasm32-wasip2
```

We have compiled the extension for this target but have not yet run it in Zed.

Run **zed: extensions** from the command palette, choose **Install Dev Extension** and select the `editors/zed` folder of the clone. Zed takes the colours from the `main` branch on GitHub, so the first install downloads a copy of the repository that takes about 400 MB on disk.

To run another copy of Exact, or to check your target platforms, add this to `settings.json`. `contract-lsp` is the server's [name in Zed](https://zed.dev/docs/configuring-languages). `binary` can also have an `env` object, whose variables replace those of your shell.

```json
{
  "lsp": {
    "contract-lsp": {
      "binary": { "path": "/path/to/exact", "arguments": ["lsp"] },
      "initialization_options": { "hosts": ["web", "ios"] }
    }
  }
}
```

To see the server's messages, run **dev: open language server logs**.

## Neovim

Put these lines in `init.lua` for [Neovim 0.11 or later](https://neovim.io/doc/user/lsp).

```lua
vim.filetype.add({ extension = { contract = "contract", forma = "forma" } })
vim.lsp.config("exact", { cmd = { "exact", "lsp" }, filetypes = { "contract", "forma" }, root_markers = { "app.contract" } })
vim.lsp.enable("exact")
```

## Helix

Add this server and language to [`languages.toml`](https://docs.helix-editor.com/languages.html).

```toml
[language-server.exact]
command = "exact"
args = ["lsp"]

[[language]]
name = "contract"
scope = "source.contract"
file-types = ["contract"]
roots = ["app.contract"]
language-servers = ["exact"]

[[language]]
name = "forma"
scope = "source.forma"
file-types = ["forma"]
roots = ["app.contract"]
language-servers = ["exact"]
```

## Check target platforms

By default the server checks Contract language rules. To include web and iOS checks, pass `{"hosts":["web","ios"]}` as the client's `initializationOptions` and restart the server. You can also choose `macos`, `android`, `linux` or `windows`. Keep your TypeScript and Rust servers enabled for those files.
