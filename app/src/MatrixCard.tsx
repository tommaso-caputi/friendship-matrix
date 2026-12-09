import { useEffect, useMemo, useRef, useState } from 'react'
import type { BleStatus, MatrixMode, MatrixSettings } from './ble'
import { clampBytes, columns, colsToHex, hexToCols } from './matrixText'
import { DrawEditor } from './DrawEditor'

const COLS = 32
const SCROLL_MS = [75, 55, 40, 28, 18] // stessa velocita' del firmware, da 1 a 5
const MODES: { id: MatrixMode; label: string }[] = [
  { id: 'clock', label: 'Orologio' },
  { id: 'text', label: 'Testo' },
  { id: 'draw', label: 'Disegno' },
  { id: 'off', label: 'Spenta' },
]

function centered(cols: number[]) {
  const pad = Math.floor((COLS - cols.length) / 2)
  return [...Array(pad).fill(0), ...cols, ...Array(COLS - pad - cols.length).fill(0)]
}

// Anteprima della matrice: 32x8 puntini, come quella vera.
export function MatrixPreview({ cols, bright }: { cols: number[]; bright: number }) {
  const on = 0.35 + (0.65 * bright) / 15
  return (
    <svg className="matrix-preview" viewBox={`0 0 ${COLS * 4} 32`} role="img" aria-label="Anteprima della matrice">
      {Array.from({ length: COLS }, (_, x) =>
        Array.from({ length: 8 }, (_, y) => {
          const lit = ((cols[x] ?? 0) >> y) & 1
          return <circle key={`${x}-${y}`} cx={x * 4 + 2} cy={y * 4 + 2} r={1.5} fill={lit ? '#ff3b30' : '#3a1f1b'} opacity={lit ? on : 1} />
        }),
      )}
    </svg>
  )
}

type Props = {
  mx: MatrixSettings
  onChange: (patch: Partial<MatrixSettings>) => void
  status: BleStatus
  // invio alle altre matrici: stato dell'ultimo invio e cosa era (testo o disegno)
  sent: '' | 'sending' | 'ok' | 'fail'
  sentKind: 'text' | 'draw'
  onSend: (m: { text: string } | { draw: string }) => void
}

// Uso "da solo" della matrice: orologio, un testo, luminosita'. I segnali in arrivo hanno sempre la precedenza.
export function MatrixCard({ mx, onChange, status, sent, sentKind, onSend }: Props) {
  const [draft, setDraft] = useState(mx.text)
  const [drawCols, setDrawCols] = useState(() => hexToCols(mx.draw))
  const drawing = useRef(false) // mentre disegni non mi riallineo a quello che rimanda la matrice
  const [erase, setErase] = useState(false) // matita o gomma
  const [bright, setBright] = useState(mx.bright)
  const [speed, setSpeed] = useState(mx.speed)
  const [frame, setFrame] = useState(0)
  const [now, setNow] = useState(() => new Date())
  const editing = useRef(false)
  const timer = useRef<number | undefined>(undefined)
  const pending = useRef<Partial<MatrixSettings>>({})

  // se la matrice cambia da sola (tocco lungo, un altro telefono) mi allineo, ma non mentre scrivi
  useEffect(() => {
    if (!editing.current) setDraft(mx.text)
  }, [mx.text])
  useEffect(() => setBright(mx.bright), [mx.bright])
  useEffect(() => setSpeed(mx.speed), [mx.speed])
  useEffect(() => {
    if (!drawing.current) setDrawCols(hexToCols(mx.draw))
  }, [mx.draw])

  // i cursori mandano il valore quando ti fermi, non a ogni pixel
  const later = (patch: Partial<MatrixSettings>) => {
    pending.current = { ...pending.current, ...patch }
    window.clearTimeout(timer.current)
    timer.current = window.setTimeout(() => {
      onChange(pending.current)
      pending.current = {}
    }, 250)
  }
  useEffect(() => () => window.clearTimeout(timer.current), [])

  const shownText = mx.mode === 'text' ? draft : ''
  const textCols = useMemo(() => columns(shownText), [shownText])
  const scrolls = textCols.length > COLS

  // orologio (i due punti lampeggiano come sulla matrice) e scorrimento del testo
  useEffect(() => {
    if (mx.mode !== 'clock') return
    const t = window.setInterval(() => setNow(new Date()), 500)
    return () => window.clearInterval(t)
  }, [mx.mode])
  useEffect(() => {
    if (mx.mode !== 'text' || !scrolls) return
    setFrame(0)
    const t = window.setInterval(() => setFrame((f) => f + 1), SCROLL_MS[speed - 1])
    return () => window.clearInterval(t)
  }, [mx.mode, scrolls, speed, textCols])

  let cols: number[] = []
  if (mx.mode === 'clock') {
    const hh = String(now.getHours()).padStart(2, '0')
    const mm = String(now.getMinutes()).padStart(2, '0')
    cols = centered(columns(`${hh}${now.getSeconds() % 2 ? ' ' : ':'}${mm}`))
  } else if (mx.mode === 'text') {
    if (!scrolls) cols = centered(textCols)
    else {
      // entra da destra ed esce tutto a sinistra, poi ricomincia
      const padded = [...Array(COLS).fill(0), ...textCols, ...Array(COLS).fill(0)]
      const k = frame % (textCols.length + COLS)
      cols = padded.slice(k, k + COLS)
    }
  }

  const textChanged = draft !== mx.text || mx.mode !== 'text'

  // disegno: la matrice si aggiorna mentre disegni (mando il disegno quando ti fermi un attimo)
  const drawTimer = useRef<number | undefined>(undefined)
  const changeDrawing = (next: number[]) => {
    setDrawCols(next)
    drawing.current = true
    later({ mode: 'draw', draw: colsToHex(next) })
    window.clearTimeout(drawTimer.current)
    drawTimer.current = window.setTimeout(() => (drawing.current = false), 1500)
  }
  useEffect(() => () => window.clearTimeout(drawTimer.current), [])
  const empty = drawCols.every((c) => c === 0)
  const canSend = status.mqtt && status.matrices !== 0 && sent !== 'sending'
  const textSent = sentKind === 'text' ? sent : ''
  const drawSent = sentKind === 'draw' ? sent : ''

  return (
    <section className="card matrix-card">
      <h2>Matrice</h2>
      {mx.mode === 'draw' ? <DrawEditor cols={drawCols} erase={erase} onChange={changeDrawing} /> : <MatrixPreview cols={cols} bright={bright} />}

      <div className="tabs four" role="tablist">
        {MODES.map((m) => (
          <button
            key={m.id}
            role="tab"
            aria-selected={mx.mode === m.id}
            className={mx.mode === m.id ? 'active' : ''}
            onClick={() =>
              onChange(
                m.id === 'text' ? { mode: 'text', text: draft } : m.id === 'draw' ? { mode: 'draw', draw: colsToHex(drawCols) } : { mode: m.id },
              )
            }
          >
            {m.label}
          </button>
        ))}
      </div>

      {mx.mode === 'text' && (
        <>
          <form
            className="name-row"
            onSubmit={(e) => {
              e.preventDefault()
              editing.current = false
              onChange({ mode: 'text', text: draft })
            }}
          >
            <input
              value={draft}
              placeholder="Scrivi qualcosa…"
              aria-label="Testo della matrice"
              onFocus={() => (editing.current = true)}
              onBlur={() => (editing.current = false)}
              onChange={(e) => setDraft(clampBytes(e.target.value))}
            />
            <button type="submit" className="primary" disabled={!textChanged}>
              Mostra
            </button>
          </form>
          {draft.length === 0 && <p className="hint">Testo vuoto: la matrice resta spenta.</p>}
          <button className="primary" disabled={!canSend || !draft.trim()} onClick={() => onSend({ text: draft.trim() })}>
            {textSent === 'sending' ? 'Invio…' : 'Invia alle altre matrici'}
          </button>
          <p className={'hint' + (textSent === 'fail' ? ' warn' : '')}>{sendHint(status, textSent, 'text')}</p>
          {scrolls && (
            <label>
              Velocità
              <input
                type="range"
                min={1}
                max={5}
                value={speed}
                onChange={(e) => {
                  setSpeed(+e.target.value)
                  later({ speed: +e.target.value })
                }}
              />
            </label>
          )}
        </>
      )}

      {mx.mode === 'draw' && (
        <>
          <p className="hint">Tocca o trascina il dito sui LED: la tua matrice cambia mentre disegni. Per spegnerli usa la gomma.</p>
          <div className="tabs" role="tablist" aria-label="Strumento">
            <button role="tab" aria-selected={!erase} className={!erase ? 'active' : ''} onClick={() => setErase(false)}>
              ✏️ Matita
            </button>
            <button role="tab" aria-selected={erase} className={erase ? 'active' : ''} onClick={() => setErase(true)}>
              🧽 Gomma
            </button>
          </div>
          <div className="button-row">
            <button className="secondary" disabled={empty} onClick={() => changeDrawing(Array(32).fill(0))}>
              Cancella
            </button>
            <button className="secondary" onClick={() => changeDrawing(drawCols.map((c) => ~c & 0xff))}>
              Inverti
            </button>
          </div>
          <button className="primary" disabled={!canSend || empty} onClick={() => onSend({ draw: colsToHex(drawCols) })}>
            {drawSent === 'sending' ? 'Invio…' : 'Invia alle altre matrici'}
          </button>
          <p className={'hint' + (drawSent === 'fail' ? ' warn' : '')}>{sendHint(status, drawSent, 'draw')}</p>
        </>
      )}

      {mx.mode !== 'off' && (
        <label>
          Luminosità
          <input
            type="range"
            min={0}
            max={15}
            value={bright}
            onChange={(e) => {
              setBright(+e.target.value)
              later({ bright: +e.target.value })
            }}
          />
        </label>
      )}
      {mx.mode === 'off' && <p className="hint">I segnali in arrivo si vedono lo stesso. Anche un tocco lungo sulla matrice la spegne e riaccende.</p>}
    </section>
  )
}

// Riga sotto "Invia alle altre matrici", per il testo e per il disegno.
function sendHint(st: BleStatus, sent: Props['sent'], kind: 'text' | 'draw') {
  const what = kind === 'text' ? 'Messaggio' : 'Disegno'
  if (sent === 'ok') return `${what} inviato!`
  if (sent === 'fail') return `${what} non inviato: la matrice non è connessa a internet.`
  if (!st.mqtt) return 'Per mandarlo alle altre serve la connessione a internet.'
  if (st.matrices === 0) return 'Nessun’altra matrice online in questo momento.'
  const who = st.matrices === undefined ? 'le altre matrici online' : st.matrices === 1 ? '1 matrice online' : `${st.matrices} matrici online`
  return kind === 'text'
    ? `Lo ricevono ${who}: segnale, poi “${st.name}: testo” scorre 3 volte.`
    : `Lo ricevono ${who}: segnale, poi il tuo nome e il disegno per 10 secondi.`
}
