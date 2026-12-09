// Testo -> colonne di pixel della matrice, con le stesse regole del firmware.
import { MATRIX_FONT } from './matrixFont'

export const TEXT_MAX_BYTES = 60 // come MX_TEXT_MAX nel firmware (byte UTF-8)

// Stesse regole del firmware: "<3" e' un cuore, il resto solo se il font lo sa disegnare.
export function glyphs(s: string): number[] {
  const out: number[] = []
  const chars = Array.from(s)
  for (let i = 0; i < chars.length; i++) {
    if (chars[i] === '<' && chars[i + 1] === '3') {
      out.push(3)
      i++
      continue
    }
    const cp = chars[i].codePointAt(0)!
    if (MATRIX_FONT[cp]) out.push(cp)
  }
  return out
}

// Colonne di pixel del testo (bit 0 = riga in alto), con una colonna vuota tra le lettere.
export function columns(s: string): number[] {
  const cols: number[] = []
  glyphs(s).forEach((g, i) => {
    if (i > 0) cols.push(0)
    cols.push(...MATRIX_FONT[g])
  })
  return cols
}

// Disegno: 32 colonne <-> 64 cifre esadecimali, come nel firmware.
export function colsToHex(cols: number[]): string {
  return Array.from({ length: 32 }, (_, i) => ((cols[i] ?? 0) & 0xff).toString(16).padStart(2, '0')).join('')
}
export function hexToCols(hex?: string): number[] {
  if (!hex || !/^[0-9a-f]{64}$/i.test(hex)) return Array(32).fill(0)
  return Array.from({ length: 32 }, (_, i) => parseInt(hex.slice(2 * i, 2 * i + 2), 16))
}

export function clampBytes(s: string) {
  const enc = new TextEncoder()
  let out = ''
  for (const ch of s) {
    if (enc.encode(out + ch).length > TEXT_MAX_BYTES) break
    out += ch
  }
  return out
}
