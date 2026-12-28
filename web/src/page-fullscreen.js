async function enterFullscreen() {
  const page = document.documentElement;
  if (document.fullscreenElement === page) return;
  try {
    await page.requestFullscreen();
  } catch (error) {
    console.warn('requestFullscreen failed', error);
  }
}
