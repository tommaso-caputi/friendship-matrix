// Giochi sul display: nomi, testi e schermata di partenza (uguale a quella in firmware/matrice/matrix.cpp).
// La partita vera si vede solo sul display.
import type { GameId, GamesInfo } from './ble'

type Game = { id: GameId; title: string; icon: string; action: string; how: string; cols: number[] }

// Disegno a sinistra + altre colonne -> 32 colonne (bit 0 in alto)
function scene(rows: string[], x0: number, y0: number, extra: (x: number) => number = () => 0): number[] {
  return Array.from({ length: 32 }, (_, x) => rows.reduce((c, row, y) => (row[x - x0] === '#' ? c | (1 << (y + y0)) : c), extra(x)))
}

export const GAMES: Game[] = [
  {
    id: 'dino',
    title: 'Dinosauro',
    icon: '🦖',
    action: 'Salta',
    how: 'Salta gli ostacoli: un punto per ognuno, sempre più veloce.',
    cols: scene(['..##', '#.##', '###.', '.#.#'], 3, 3, (x) => (x % 8 ? 1 << 7 : 0) | (x === 18 || x === 26 || x === 27 ? 0b1100000 : 0)),
  },
  {
    id: 'tower',
    title: 'Torre',
    icon: '🧱',
    action: 'Ferma',
    how: 'Ferma ogni blocco sopra quello prima: quello che sporge si perde. Tre incastri perfetti di fila lo riallargano.',
    cols: scene(['..........', '...####...', '..........', '...####...', '..######..', '.########.', '##########', '##########'], 11, 0),
  },
  {
    id: 'flappy',
    title: 'Flappy',
    icon: '🐤',
    action: 'Vola',
    how: 'Ogni tocco è una spinta in su: passa nei varchi senza cadere.',
    cols: scene(['..........##', '..........##', '.###........', '##.##.......', '#######.....', '.####.......', '..........##', '..........##'], 6, 0, (x) =>
      x === 26 || x === 27 ? 0b10000111 : 0,
    ),
  },
  {
    id: 'reflex',
    title: 'Riflessi',
    icon: '⚡',
    action: 'Tocca il cuore',
    how: 'Il display si accende a sorpresa: vince chi tocca il cuore per primo. Sfida gli altri display (chi tocca il cuore accetta) o gioca da solo.',
    cols: scene(['...##.', '..##..', '.##...', '#####.', '..##..', '.##...', '##....', '#.....'], 4, 0),
  },
]

// Nei riflessi il punteggio è 1000 - millisecondi (firmware/matrice/reflex.h), così il più alto resta il migliore.
export const showScore = (id: GameId, points: number) => (id === 'reflex' ? (points ? `${1000 - points} ms` : '–') : `${points}`)

export const gameActive = (g?: GamesInfo) => !!g && g.state !== 'idle'
export const gameOf = (id: GameId) => GAMES.find((g) => g.id === id) ?? GAMES[0]

// Classifica del gruppo in un gioco, dal migliore; me = questo display.
export function ranking(g: GamesInfo, id: GameId, name: string): { name: string; best: number; me: boolean }[] {
  const all = g.others.map((o) => ({ name: o.n, best: o[id] ?? 0, me: false }))
  all.push({ name, best: g.best[id] ?? 0, me: true })
  return all.filter((r) => r.best > 0).sort((a, b) => b.best - a.best)
}
