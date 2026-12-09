import { useLayoutEffect, useRef } from 'react'

const COLS = 32
const ROWS = 8
const CELL = 4

type Props = {
  cols: number[] // 32 colonne, bit 0 = riga in alto
  erase: boolean // gomma: spegne i LED invece di accenderli
  onChange: (cols: number[]) => void
}

// Editor a pixel 32x8, disegnato come la matrice vera. Si tocca (o si trascina il dito) per accendere i LED
// (un LED gia' acceso resta acceso); con la gomma li spegne.
export function DrawEditor({ cols, erase, onChange }: Props) {
  const svg = useRef<SVGSVGElement>(null)
  const painting = useRef<boolean | null>(null) // true = accendo, false = spengo, null = dito alzato
  const current = useRef(cols) // ultimo disegno, aggiornato subito anche durante il trascinamento
  useLayoutEffect(() => {
    current.current = cols
  }, [cols])

  const cellAt = (e: React.PointerEvent) => {
    // dal punto sullo schermo alle coordinate del disegno (tiene conto di padding e proporzioni)
    const m = svg.current?.getScreenCTM()
    if (!m) return null
    const pt = new DOMPoint(e.clientX, e.clientY).matrixTransform(m.inverse())
    const x = Math.floor(pt.x / CELL)
    const y = Math.floor(pt.y / CELL)
    return x >= 0 && x < COLS && y >= 0 && y < ROWS ? { x, y } : null
  }

  const paint = (x: number, y: number, on: boolean) => {
    const c = current.current
    const lit = ((c[x] ?? 0) >> y) & 1
    if (!!lit === on) return
    const next = [...c]
    next[x] = on ? next[x] | (1 << y) : next[x] & ~(1 << y)
    current.current = next
    onChange(next)
  }

  return (
    <svg
      ref={svg}
      className="matrix-preview draw-editor"
      viewBox={`0 0 ${COLS * CELL} ${ROWS * CELL}`}
      role="img"
      aria-label="Disegno della matrice: tocca i LED per accenderli o spegnerli"
      onPointerDown={(e) => {
        const p = cellAt(e)
        if (!p) return
        e.currentTarget.setPointerCapture(e.pointerId)
        painting.current = !erase
        paint(p.x, p.y, painting.current)
      }}
      onPointerMove={(e) => {
        if (painting.current === null) return
        const p = cellAt(e)
        if (p) paint(p.x, p.y, painting.current)
      }}
      onPointerUp={() => (painting.current = null)}
      onPointerCancel={() => (painting.current = null)}
    >
      {Array.from({ length: COLS }, (_, x) =>
        Array.from({ length: ROWS }, (_, y) => {
          const lit = ((cols[x] ?? 0) >> y) & 1
          return <circle key={`${x}-${y}`} cx={x * CELL + 2} cy={y * CELL + 2} r={1.55} fill={lit ? '#ff3b30' : '#3a1f1b'} />
        }),
      )}
    </svg>
  )
}
