// Compile the original pure functions once for hosts with a JavaScript
// engine. No user spreadsheet is passed to the bundler.
import { resolve, dirname } from "node:path";
const dir = resolve(import.meta.dir, "../apps/sheet");
const out = process.argv[2];
if (!out) throw new Error("Expected output path");
const stock = await Bun.file(resolve(dir,"Stock.tsv")).text();
const transpiler = new Bun.Transpiler({loader:"ts",target:"browser"});
const source = await Bun.file(resolve(dir,"app.ts")).text();
const body = transpiler.transformSync(source.replace(/^export function /gm, "function "));
const script = "globalThis.exactSheet=(()=>{\n" + body +
  "\nreturn {calculate,sortRows,stock:" + JSON.stringify(stock) + "};\n})();\n";
await Bun.write(out, script);
if (process.argv.includes("--header")) {
  const lines = script.split("\n").map(line =>
    JSON.stringify(line+"\n").replaceAll("?", "\\?")).join("\n");
  await Bun.write(resolve(dirname(out),"sheet-js.h"),"static const char sheet_js[]=\n"+lines+";\n");
}
