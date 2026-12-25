// Il dinosauro fermo, per l'anteprima: la partita vera si vede solo sul display (disegno in firmware/matrice/matrix.cpp).
import type { GameInfo } from './ble'

const DINO = ['..##', '#.##', '###.', '.#.#']

export const gameActive = (g?: GameInfo) => !!g && g.state !== 'idle'

export const DINO_COLS: number[] = Array.from({ length: 32 }, (_, x) => {
  let col = x % 8 ? 1 << 7 : 0
  DINO.forEach((row, y) => {
    if (row[x - 3] === '#') col |= 1 << (y + 3)
  })
  if (x === 18 || x === 26 || x === 27) col |= 0b1100000 // due ostacoli
  return col
})

// Classifica del gruppo, dal migliore; me = questo display.
export function ranking(g: GameInfo, name: string): { name: string; best: number; me: boolean }[] {
  const all = g.others.map((o) => ({ name: o.n, best: o.b, me: false }))
  if (g.best) all.push({ name, best: g.best, me: true })
  return all.sort((a, b) => b.best - a.best)
}
