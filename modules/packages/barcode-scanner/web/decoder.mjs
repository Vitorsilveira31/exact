// Reads the codes in one picture at a time for a browser that cannot read them itself.
import { prepareZXingModule, readBarcodes } from 'zxing-wasm/reader';
import wasm from 'zxing-wasm/reader/zxing_reader.wasm';

const NAMES = {
  aztec: 'Aztec', codabar: 'Codabar', code_39: 'Code39', code_93: 'Code93', code_128: 'Code128',
  data_matrix: 'DataMatrix', ean_8: 'EAN8', ean_13: 'EAN13', itf: 'ITF', pdf417: 'PDF417',
  qr_code: 'QRCode', upc_a: 'UPCA', upc_e: 'UPCE',
};
const canvas = new OffscreenCanvas(1, 1);
const context = canvas.getContext('2d', { willReadFrequently: true });
prepareZXingModule({ overrides: { locateFile: () => new URL(wasm, import.meta.url).href } });

onmessage = async ({ data: { picture, formats } }) => {
  try {
    const { width, height } = Object.assign(canvas, { width: picture.width, height: picture.height });
    context.drawImage(picture, 0, 0);
    picture.close();
    const found = await readBarcodes(context.getImageData(0, 0, width, height), {
      formats: formats.map((f) => NAMES[f]),
      maxNumberOfSymbols: 16,
    });
    postMessage(found.filter((code) => code.isValid).map((code) => ({
      // The text of a UPC-E code is its long number. The printed digits stand beside it.
      rawValue: code.format === 'UPCE' ? JSON.parse(code.extra).UPCE : code.text,
      format: Object.keys(NAMES).find((f) => NAMES[f] === code.format),
      cornerPoints: ['topLeft', 'topRight', 'bottomRight', 'bottomLeft'].map((at) => code.position[at]),
    })));
  } catch (error) {
    console.error(error);
    postMessage(null);
  }
};
