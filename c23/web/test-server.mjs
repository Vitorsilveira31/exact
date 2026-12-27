// Run the upstream demo server twice at the same loopback address. Its
// per-channel revisions start from scratch, and the displayed sandbox
// address is a real input from /api/meta in both runs.
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import {createServer} from 'node:net';
import {createInterface} from 'node:readline';

async function portPair() {
  // The demo server binds the next port for its isolated sandbox.
  for (let n=0;n<8;n++) {
    const main=createServer(), sandbox=createServer();
    try {
      main.listen(0,'127.0.0.1');
      await once(main,'listening');
      const {port}=main.address();
      if (port===65535) continue;
      sandbox.listen(port+1,'127.0.0.1');
      await once(sandbox,'listening');
      return port;
    } catch (error) {
      if (error.code!=='EADDRINUSE') throw error;
    } finally {
      if (sandbox.listening) sandbox.close();
      if (main.listening) main.close();
    }
  }
  throw Error('No adjacent loopback ports available for SDUI');
}

export async function demoPair(exercise) {
  const binary=process.env.EXACT_SDUI_SERVER;
  if (!binary) throw Error('Set EXACT_SDUI_SERVER to the built Rust sdui_demo_server example');
  const port=await portPair();
  const origin='http://127.0.0.1:'+port, sandbox='http://127.0.0.1:'+(port+1);
  async function run(variant) {
    const child=spawn(binary,['--bind','127.0.0.1','--port',String(port)],{stdio:['ignore','pipe','inherit']});
    await once(child,'spawn');
    const closed=once(child,'close');
    const lines=createInterface({input:child.stdout});
    const timeout=setTimeout(()=>child.kill(),90000);
    try {
      for await (const line of lines) {
        if (line!=='READY '+origin+' SANDBOX '+sandbox) continue;
        clearTimeout(timeout);
        return await exercise(variant,{origin,sandbox});
      }
      throw Error('SDUI demo server exited before announcing its ports');
    } finally {
      clearTimeout(timeout);
      lines.close();
      child.kill();
      await closed;
    }
  }
  return [await run('c23'),await run('reference')];
}
