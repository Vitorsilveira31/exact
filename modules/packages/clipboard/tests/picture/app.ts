import { writePng } from "@exact/clipboard";

export const grants = `clipboard.write`;

// One red pixel.
const picture = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGP4z8AAAAMBAQDJ/pLvAAAAAElFTkSuQmCC";

export async function copyPicture(): Promise<string> {
  await writePng({ png: Uint8Array.from(atob(picture), (byte) => byte.charCodeAt(0)) });
  return "Copied";
}
