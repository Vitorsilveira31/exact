// Run the original numbered-frame tests with a C23 publisher instead of Cargo.
// Bun invokes it twice, once with the original fixture and once with autoplay.
import {mkdtempSync, writeFileSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

const root=mkdtempSync(join(tmpdir(),'exact-c23-video-'));
try {
  const publisher=join(root,'publish');
  writeFileSync(publisher,`#!/bin/sh
set -eu
test "$1" = --static-web && test "$2" = build && test "$4" = --out || exit 2
make -s web APP="$3/app.contract"
mkdir -p "$5"
cp build/web/index.html "$5/index.html"
`,{mode:0o700});
  const env={...process.env,EXACT_WEB_PUBLISHER:publisher};
  if (!env.CHROME && env.CHROMIUM_PATH) env.CHROME=env.CHROMIUM_PATH;
  const test=Bun.spawn(['bun','test','../web/tests/video-part.test.mjs'],{
    env,
    stdout:'inherit',stderr:'inherit',
  });
  process.exitCode=await test.exited;
} finally { rmSync(root,{recursive:true,force:true}); }
