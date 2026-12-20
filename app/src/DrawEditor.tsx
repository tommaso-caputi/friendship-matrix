import { useLayoutEffect, useRef } from 'react'

const COLS = 32
const ROWS = 8
const CELL = 4

type Props = {
  cols: number[] // 32 colonne, bit 0 = riga in alto
  erase: boolean // gomma: spegne i LED invece di accenderli
  onChange: (cols: number[]) => void
  onStrokeStart?: () => void // inizio di un tratto (per "Annulla")
  rotated?: boolean // l'editor e' ruotato di 90 gradi in senso orario (telefono in verticale)
  className?: string
}

// Editor a pixel 32x8, disegnato come la matrice vera. Si tocca (o si trascina il dito) per accendere i LED
// (un LED gia' acceso resta acceso); con la gomma li spegne.
export function DrawEditor({ cols, erase, onChange, onStrokeStart, rotated = false, className = '' }: Props) {
  const svg = useRef<SVGSVGElement>(null)
  const painting = useRef<boolean | null>(null) // true = accendo, false = spengo, null = dito alzato
  const current = useRef(cols) // ultimo disegno, aggiornato subito anche durante il trascinamento
  useLayoutEffect(() => {
    current.current = cols
  }, [cols])

  // Dal punto sullo schermo al LED. Lo calcolo a mano (non con getScreenCTM) perche' con l'editor ruotato via CSS
  // non tutti i browser tengono conto della rotazione.
  const cellAt = (e: React.PointerEvent) => {
    const el = svg.current
    if (!el) return null
    const r = el.getBoundingClientRect()
    // dimensioni e punto nel sistema dell'svg prima della rotazione
    const w = rotated ? r.height : r.width
    const h = rotated ? r.width : r.height
    const lx = rotated ? e.clientY - r.top : e.clientX - r.left
    const ly = rotated ? r.right - e.clientX : e.clientY - r.top
    // l'svg mantiene le proporzioni (meet): disegno centrato con bordi vuoti
    const vw = COLS * CELL
    const vh = ROWS * CELL
    const s = Math.min(w / vw, h / vh)
    const x = Math.floor((lx - (w - vw * s) / 2) / s / CELL)
    const y = Math.floor((ly - (h - vh * s) / 2) / s / CELL)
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
      className={'matrix-preview draw-editor ' + className}
      viewBox={`0 0 ${COLS * CELL} ${ROWS * CELL}`}
      preserveAspectRatio="xMidYMid meet"
      role="img"
      aria-label="Disegno del display: tocca i LED per accenderli o spegnerli"
      onPointerDown={(e) => {
        const p = cellAt(e)
        if (!p) return
        e.currentTarget.setPointerCapture(e.pointerId)
        onStrokeStart?.()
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
          return <circle key={`${x}-${y}`} cx={x * CELL + 2} cy={y * CELL + 2} r={1.55} className={lit ? 'led on' : 'led'} />
        }),
      )}
    </svg>
  )
}
