import { samples, show } from "local/sleep";

type Sample = { start: number; end: number };

/** Runs after each delivery of HealthKit, also while no window is open. */
export async function keepNights(): Promise<boolean> {
  const nights = JSON.parse(await samples()) as Sample[];
  const seconds = nights.reduce((sum, night) => sum + night.end - night.start, 0);
  const hours = (seconds / 3600).toFixed(1);
  return await show({ text: `${hours} hours asleep` });
}
