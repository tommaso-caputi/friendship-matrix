import { useCallback, useEffect, useLayoutEffect, useMemo, useRef, useState } from 'react'
import type { BleStatus, MatrixMode, MatrixPatch, MatrixSettings, TimerCommand } from './ble'
import { clampBytes, columns, hexToCols } from './matrixText'
import { weatherCols } from './weather'
import { WeatherPanel } from './WeatherPanel'
import { TimerPanel } from './TimerPanel'
import { NightCard } from './NightCard'
import { gameActive, gameOf } from './games'
import { timerActive, timerCols, timerVisible } from './timer'

const COLS = 32
const SCROLL_MS = [75, 55, 40, 28, 18] // stessa velocita' del firmware, da 1 a 5
const ALT_MS = 8000 // Meteo: ogni quanto si alterna con l'orologio, come nel firmware

const MODES: { id: MatrixMode; label: string; icon: string }[] = [
  { id: 'clock', label: 'Orologio', icon: '🕒' },
  { id: 'weather', label: 'Meteo', icon: '⛅' },
  { id: 'text', label: 'Testo', icon: '💬' },
  { id: 'draw', label: 'Disegno', icon: '✏️' },
  { id: 'off', label: 'Spento', icon: '⏻' },
]

function centered(cols: number[]) {
  const pad = Math.floor((COLS - cols.length) / 2)
  return [...Array(pad).fill(0), ...cols, ...Array(COLS - pad - cols.length).fill(0)]
}

// Anteprima della matrice: 32x8 puntini, come quella vera.
export function MatrixPreview({ cols, bright, className = '' }: { cols: number[]; bright: number; className?: string }) {
  const on = 0.35 + (0.65 * bright) / 15
  return (
    <svg className={'matrix-preview ' + className} viewBox={`0 0 ${COLS * 4} 32`} role="img" aria-label="Anteprima del display">
      {Array.from({ length: COLS }, (_, x) =>
        Array.from({ length: 8 }, (_, y) => {
          const lit = ((cols[x] ?? 0) >> y) & 1
          return <circle key={`${x}-${y}`} cx={x * 4 + 2} cy={y * 4 + 2} r={1.5} className={lit ? 'led on' : 'led'} opacity={lit ? on : 1} />
        }),
      )}
    </svg>
  )
}

// Luminosita' vera in questo momento: di notte e' sempre al minimo.
export const liveBright = (mx: MatrixSettings) => (mx.night?.now ? 0 : mx.bright)

// Quello che la matrice sta mostrando adesso, ricostruito nell'app (orologio, meteo, testo che scorre...).
// text = testo da mostrare in modalita' Testo (la bozza che stai scrivendo, se c'e').
export function useLiveCols(mx: MatrixSettings, text = mx.text): number[] {
  const [ms, setMs] = useState(() => Date.now())
  const textCols = useMemo(() => (mx.mode === 'text' ? columns(text) : []), [mx.mode, text])
  const scrolls = textCols.length > COLS
  const timer = timerVisible(mx.timer) ? mx.timer : undefined // copre la modalita'
  const timerOn = !!timer

  useEffect(() => {
    if (!timerOn) return
    setMs(Date.now())
    const t = window.setInterval(() => setMs(Date.now()), 250)
    return () => window.clearInterval(t)
  }, [timerOn])
  // orologio e meteo: ogni mezzo secondo (due punti che lampeggiano, icone che si muovono)
  useEffect(() => {
    if (mx.mode !== 'clock' && mx.mode !== 'weather') return
    const t = window.setInterval(() => setMs(Date.now()), 500)
    return () => window.clearInterval(t)
  }, [mx.mode])
  // testo lungo: scorre
  const [frame, setFrame] = useState(0)
  useEffect(() => {
    if (mx.mode !== 'text' || !scrolls) return
    setFrame(0)
    const t = window.setInterval(() => setFrame((f) => f + 1), SCROLL_MS[mx.speed - 1] ?? 40)
    return () => window.clearInterval(t)
  }, [mx.mode, scrolls, mx.speed, textCols])

  const now = new Date(ms)
  const clock = () => {
    const hh = String(now.getHours()).padStart(2, '0')
    const mm = String(now.getMinutes()).padStart(2, '0')
    return centered(columns(`${hh}${now.getSeconds() % 2 ? ' ' : ':'}${mm}`))
  }
  if (mx.games && gameActive(mx.games)) return gameOf(mx.games.id).cols
  if (timer) return timerCols(timer, ms)
  if (mx.night?.blank) return Array(COLS).fill(0)
  switch (mx.mode) {
    case 'clock':
      return clock()
    case 'weather':
      if (mx.alt && Math.floor(now.getTime() / ALT_MS) % 2 === 1) return clock()
      return weatherCols(mx.wx, Math.floor(now.getTime() / 500) % 2 === 1)
    case 'draw':
      return hexToCols(mx.draw)
    case 'text': {
      if (!scrolls) return centered(textCols)
      // entra da destra ed esce tutto a sinistra, poi ricomincia
      const padded = [...Array(COLS).fill(0), ...textCols, ...Array(COLS).fill(0)]
      const k = frame % (textCols.length + COLS)
      return padded.slice(k, k + COLS)
    }
    default:
      return Array(COLS).fill(0)
  }
}

// I cursori (e il disegno) mandano il valore quando ti fermi, non a ogni pixel.
// Se la scheda si chiude prima, quello che resta viene mandato subito.
export function useDebouncedChange(onChange: (patch: MatrixPatch) => void, ms = 250) {
  const timer = useRef<number | undefined>(undefined)
  const pending = useRef<MatrixPatch>({})
  const cb = useRef(onChange)
  useLayoutEffect(() => {
    cb.current = onChange
  }, [onChange])
  const flush = useCallback(() => {
    window.clearTimeout(timer.current)
    if (Object.keys(pending.current).length) cb.current(pending.current)
    pending.current = {}
  }, [])
  useEffect(() => flush, [flush])
  return useCallback(
    (patch: MatrixPatch) => {
      pending.current = { ...pending.current, ...patch }
      window.clearTimeout(timer.current)
      timer.current = window.setTimeout(flush, ms)
    },
    [flush, ms],
  )
}

export type SendState = '' | 'sending' | 'ok' | 'fail'

type Props = {
  mx: MatrixSettings
  onChange: (patch: MatrixPatch) => void
  status: BleStatus
  sent: SendState // invio di un testo alle altre matrici
  sentKind: 'text' | 'draw'
  onSend: (m: { text: string }) => void
  onOpenDraw: () => void // vai alla scheda Disegna
  onTimer: (c: TimerCommand) => void
}

// Scheda "Display": cosa mostra la matrice quando non arrivano segnali, e la luminosita'.
export function MatrixTab({ mx, onChange, status, sent, sentKind, onSend, onOpenDraw, onTimer }: Props) {
  const [draft, setDraft] = useState(mx.text)
  const [bright, setBright] = useState(mx.bright)
  const [speed, setSpeed] = useState(mx.speed)
  const editing = useRef(false)
  const later = useDebouncedChange(onChange)
  // il timer non e' una modalita' del display: il suo riquadro si apre qui, senza cambiare niente finche' non lo avvii
  const [timerOpen, setTimerOpen] = useState(() => timerVisible(mx.timer) || mx.timer?.state === 'done')
  const showsTimer = timerVisible(mx.timer)
  useEffect(() => {
    if (showsTimer) setTimerOpen(true)
  }, [showsTimer])
  const mode = timerOpen ? 'timer' : mx.mode
  const weatherSupported = mx.alt !== undefined // firmware con il meteo

  // se la matrice cambia da sola (tocco lungo, un altro telefono) mi allineo, ma non mentre scrivi
  useEffect(() => {
    if (!editing.current) setDraft(mx.text)
  }, [mx.text])
  useEffect(() => setBright(mx.bright), [mx.bright])
  useEffect(() => setSpeed(mx.speed), [mx.speed])

  const cols = useLiveCols({ ...mx, bright, speed }, mx.mode === 'text' ? draft : mx.text)
  const textChanged = draft !== mx.text || mx.mode !== 'text'
  const scrolls = columns(draft).length > COLS
  const canSend = status.mqtt && status.matrices !== 0 && sent !== 'sending'
  const textSent = sentKind === 'text' ? sent : ''

  return (
    <>
      <section className="preview-hero">
        <MatrixPreview cols={cols} bright={liveBright({ ...mx, bright })} className="large" />
        <p className="hint center">{modeCaption(mx)}</p>
      </section>

      <div className="mode-grid" role="tablist" aria-label="Cosa mostra il display">
        {MODES.filter((m) => m.id !== 'weather' || weatherSupported).map((m) => (
          <button
            key={m.id}
            role="tab"
            aria-selected={mode === m.id}
            className={'mode-tile' + (mode === m.id ? ' active' : '')}
            onClick={() => {
              setTimerOpen(false)
              onChange(m.id === 'text' ? { mode: 'text', text: draft } : { mode: m.id })
            }}
          >
            <span className="mode-icon" aria-hidden="true">
              {m.icon}
            </span>
            {m.label}
          </button>
        ))}
        {mx.timer && (
          <button
            role="tab"
            aria-selected={timerOpen}
            className={'mode-tile' + (timerOpen ? ' active' : '')}
            onClick={() => {
              setTimerOpen(true)
              if (timerActive(mx.timer) && !mx.timer?.shown) onTimer({ do: 'show' })
            }}
          >
            <span className="mode-icon" aria-hidden="true">
              ⏳
            </span>
            Timer
          </button>
        )}
      </div>

      {timerOpen && mx.timer && <TimerPanel timer={mx.timer} onTimer={onTimer} />}

      {mode === 'weather' && <WeatherPanel mx={mx} onChange={onChange} />}

      {mode === 'text' && (
        <section className="card">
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
              aria-label="Testo del display"
              onFocus={() => (editing.current = true)}
              onBlur={() => (editing.current = false)}
              onChange={(e) => setDraft(clampBytes(e.target.value))}
            />
            <button type="submit" className="primary" disabled={!textChanged}>
              Mostra
            </button>
          </form>
          {draft.length === 0 && <p className="hint">Testo vuoto: il display resta spento.</p>}
          <p className="hint">Scrivi &lt;3 per un cuore.</p>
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
          <button className="primary" disabled={!canSend || !draft.trim()} onClick={() => onSend({ text: draft.trim() })}>
            {textSent === 'sending' ? 'Invio…' : 'Invia agli altri display'}
          </button>
          <p className={'hint' + (textSent === 'fail' ? ' warn' : '')}>{sendHint(status, textSent, 'text')}</p>
        </section>
      )}

      {mode === 'draw' && (
        <section className="card">
          <p className="hint">Il display mostra il tuo disegno. Per cambiarlo o mandarlo agli amici vai su Disegna.</p>
          <button className="secondary" onClick={onOpenDraw}>
            Apri Disegna
          </button>
        </section>
      )}

      {mode === 'off' && (
        <section className="card">
          <p className="hint">I segnali in arrivo si vedono lo stesso. Anche un tocco lungo sul cuore lo spegne e riaccende.</p>
        </section>
      )}

      {mode !== 'off' && (
        <section className="card">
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
          {mx.night?.now && <p className="hint">Adesso è notte: i LED restano al minimo, questa vale di giorno.</p>}
        </section>
      )}

      {mx.night && <NightCard night={mx.night} clock={status.clock} onChange={(night) => onChange({ night })} />}
    </>
  )
}

function modeCaption(mx: MatrixSettings) {
  if (gameActive(mx.games)) return 'Si sta giocando'
  if (timerVisible(mx.timer)) return mx.timer?.kind === 'pomo' ? 'Pomodoro' : 'Timer'
  if (mx.night?.blank && mx.mode !== 'off') return 'Modalità notte: LED spenti'
  switch (mx.mode) {
    case 'clock':
      return 'Orologio'
    case 'weather':
      return mx.wx && 'place' in mx.wx ? `Meteo di ${mx.wx.place}${mx.alt ? ', alternato all’orologio' : ''}` : 'Meteo: scegli la città'
    case 'text':
      return 'Il tuo testo'
    case 'draw':
      return 'Il tuo disegno'
    default:
      return 'Display spento'
  }
}

// Riga sotto "Invia alle altre matrici", per il testo e per il disegno.
export function sendHint(st: BleStatus, sent: SendState, kind: 'text' | 'draw') {
  const what = kind === 'text' ? 'Messaggio' : 'Disegno'
  if (sent === 'ok') return `${what} inviato!`
  if (sent === 'fail') return `${what} non inviato: il display non è connesso a internet.`
  if (!st.mqtt) return 'Per mandarlo agli altri serve la connessione a internet.'
  if (st.matrices === 0) return 'Nessun altro display online in questo momento.'
  const who = st.matrices === undefined ? 'gli altri display online' : st.matrices === 1 ? '1 display online' : `${st.matrices} display online`
  return kind === 'text'
    ? `Lo ricevono ${who}: segnale, poi “${st.name}: testo” scorre 3 volte.`
    : `Lo ricevono ${who}: segnale, poi il tuo nome e il disegno per 10 secondi.`
}
