import { refresh } from "local/feeds";

/** Runs when the app opens and on each wake, also while no window is open. */
export async function refreshFeeds(): Promise<boolean> {
  return await refresh();
}
