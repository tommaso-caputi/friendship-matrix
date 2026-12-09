// Genera src/matrixFont.ts dal font della libreria MD_MAX72XX (quello che usa la matrice),
// cosi' l'anteprima nell'app e' identica a cio' che si vede davvero.
// Uso: node tools/gen-matrix-font.mjs ~/Documents/Arduino/libraries/MD_MAX72XX/src/MD_MAX72xx_font.cpp
import { readFileSync, writeFileSync } from 'node:fs'

const src = readFileSync(process.argv[2], 'utf8')
const start = src.indexOf('#if USE_NEW_FONT', src.indexOf('_sysfont[]'))
const end = src.indexOf('#else', start)
const glyphs = {}
for (const line of src.slice(start, end).split('\n')) {
  const m = line.match(/^\s*([\d,\s]+?),?\s*\/\/\s*(\d+)\s*-/)
  if (!m) continue
  const nums = m[1].split(',').map((s) => s.trim()).filter(Boolean).map(Number)
  const code = Number(m[2])
  if (code === 3 || (code >= 32 && code <= 126) || code >= 160) glyphs[code] = nums.slice(1, 1 + nums[0])
}
const body = Object.entries(glyphs).map(([c, cols]) => `  ${c}: [${cols.join(', ')}],`).join('\n')
writeFileSync(
  new URL('../src/matrixFont.ts', import.meta.url),
  `// Generato da tools/gen-matrix-font.mjs: font di MD_MAX72XX (colonne, bit 0 = riga in alto). Non modificare a mano.\nexport const MATRIX_FONT: Record<number, number[]> = {\n${body}\n}\n`,
)
console.log('glifi:', Object.keys(glyphs).length)
