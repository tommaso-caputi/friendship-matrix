// Timer e pomodoro: conto alla rovescia lato app e anteprima, uguale a updateTimer() in firmware/matrice/matrix.cpp.
import type { TimerInfo } from './ble'

const COLS = 32
type Icon = readonly string[]

const DIGITS: Icon[] = [
  ['.##.', '#..#', '#..#', '#..#', '.##.'], ['..#.', '.##.', '..#.', '..#.', '.###'],
  ['###.', '...#', '.##.', '#...', '####'], ['###.', '...#', '.##.', '...#', '###.'],
  ['#..#', '#..#', '####', '...#', '...#'], ['####', '#...', '###.', '...#', '###.'],
  ['.##.', '#...', '###.', '#..#', '.##.'], ['####', '...#', '..#.', '.#..', '.#..'],
  ['.##.', '#..#', '.##.', '#..#', '.##.'], ['.##.', '#..#', '.###', '...#', '.##.'],
]
const GLASS: Icon = ['#####', '.###.', '..#..', '.###.', '#####']
const TOMATO: Icon = ['..#..', '.###.', '#####', '#####', '.###.']
const CUP: Icon = ['####.', '#####', '#####', '####.', '.##..']

export const timerActive = (t?: TimerInfo) => t?.state === 'run' || t?.state === 'pause'
export const timerVisible = (t?: TimerInfo) => timerActive(t) && !!t?.shown

// Millisecondi che mancano: il display manda "left" una volta, poi conta l'app da quando l'ha ricevuto.
export function timerLeft(t: TimerInfo, now: number): number {
  const left = t.left ?? 0
  return t.state === 'run' ? Math.max(0, left - Math.max(0, now - (t.at ?? now))) : left
}

export function timerText(ms: number): string {
  const s = Math.ceil(ms / 1000)
  return `${String(Math.floor(s / 60)).padStart(2, '0')}:${String(s % 60).padStart(2, '0')}`
}

export function timerCols(t: TimerInfo, now: number): number[] {
  const cols: number[] = Array(COLS).fill(0)
  const sprite = (icon: Icon, x0: number) =>
    icon.forEach((row, y) => [...row].forEach((c, x) => {
      if (c === '#') cols[x0 + x] |= 1 << y
    }))
  const left = timerLeft(t, now)
  const text = timerText(left)
  const w = [...text].reduce((n, c) => n + (c === ':' ? 2 : 5), -1)
  const icon = w + 7 <= COLS // da 100 minuti in su l'icona non ci sta
  let x = Math.floor((COLS - w - (icon ? 7 : 0)) / 2)
  if (icon) {
    sprite(t.kind !== 'pomo' ? GLASS : t.rest ? CUP : TOMATO, x)
    x += 7
  }
  if (t.state !== 'pause' || Math.floor(now / 500) % 2 === 0) {
    for (const c of text) {
      if (c === ':') {
        cols[x] |= 0b01010
        x += 2
      } else {
        sprite(DIGITS[+c], x)
        x += 5
      }
    }
  }
  const bar = t.total ? Math.ceil((left * COLS) / t.total) : 0
  for (let i = 0; i < bar; i++) cols[i] |= 0b11000000
  return cols
}
