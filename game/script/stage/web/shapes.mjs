/** The game's own shapes, or one zero byte for none. The page sets where they are. */
export default async (base, signal) => {
  const reply = await fetch(new URL('./shapes.bin', base), { signal });
  return reply.ok ? new Uint8Array(await reply.arrayBuffer()) : new Uint8Array(1);
};
