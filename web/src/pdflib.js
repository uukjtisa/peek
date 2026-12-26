// The viewer's half of PDF.js looks for the other half here.
import * as lib from 'pdfjs-dist/build/pdf.mjs';
globalThis.pdfjsLib = lib;
export { lib };
