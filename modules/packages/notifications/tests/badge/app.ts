import { setAppBadge } from "@exact/notifications";

export async function show(count: number): Promise<{ shown: number }> {
  await setAppBadge({ count });
  return { shown: count };
}
