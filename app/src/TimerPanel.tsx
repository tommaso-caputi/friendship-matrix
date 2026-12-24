import { useEffect, useState, type ReactNode } from 'react'
import type { TimerCommand, TimerInfo } from './ble'
import { timerActive, timerLeft, timerText } from './timer'

const PRESETS = [5, 10, 15, 30, 60]
const KEY = 'friendship-matrix/timer' // ultime durate usate
type Saved = { kind: 'timer' | 'pomo'; min: number; work: number; rest: number; rounds: number }
const DEFAULTS: Saved = { kind: 'timer', min: 10, work: 25, rest: 5, rounds: 4 }

function load(): Saved {
  try {
    return { ...DEFAULTS, ...JSON.parse(localStorage.getItem(KEY) ?? '{}') }
  } catch {
    return DEFAULTS
  }
}

// Riquadro del timer: scelta delle durate, oppure tempo che manca con pausa e stop.
// Il tempo lo tiene il display: si puo' chiudere l'app e continua.
export function TimerPanel({ timer, onTimer }: { timer: TimerInfo; onTimer: (c: TimerCommand) => void }) {
  const [cfg, setCfg] = useState(load)
  const [now, setNow] = useState(() => Date.now())
  const active = timerActive(timer)

  useEffect(() => {
    if (!active) return
    setNow(Date.now())
    const t = window.setInterval(() => setNow(Date.now()), 250)
    return () => window.clearInterval(t)
  }, [active])

  if (timer.state === 'done') {
    return (
      <section className="card timer-card">
        <p className="timer-time">Fine!</p>
        <p className="hint center">{timer.kind === 'pomo' ? 'Pomodoro finito.' : 'Tempo scaduto.'}</p>
        <button className="primary" onClick={() => onTimer({ do: 'stop' })}>
          OK
        </button>
      </section>
    )
  }

  if (active) {
    const paused = timer.state === 'pause'
    const what = timer.kind === 'pomo' ? `${timer.rest ? 'Pausa' : 'Lavoro'} · ciclo ${timer.round} di ${timer.rounds}` : 'Timer'
    return (
      <section className="card timer-card">
        <p className="hint center">
          {what}
          {paused && ' · fermo'}
        </p>
        <p className="timer-time" role="timer">
          {timerText(timerLeft(timer, now))}
        </p>
        <div className="button-row">
          <button className="primary" onClick={() => onTimer({ do: paused ? 'resume' : 'pause' })}>
            {paused ? 'Riprendi' : 'Metti in pausa'}
          </button>
          <button className="secondary" onClick={() => onTimer({ do: 'stop' })}>
            Ferma
          </button>
        </div>
        {!timer.shown && (
          <button className="ghost" onClick={() => onTimer({ do: 'show' })}>
            Mostra sul display
          </button>
        )}
      </section>
    )
  }

  const set = (patch: Partial<Saved>) => setCfg((c) => ({ ...c, ...patch }))
  const start = () => {
    localStorage.setItem(KEY, JSON.stringify(cfg))
    onTimer(
      cfg.kind === 'pomo'
        ? { do: 'start', kind: 'pomo', work: cfg.work, rest: cfg.rest, rounds: cfg.rounds }
        : { do: 'start', kind: 'timer', min: cfg.min },
    )
  }

  return (
    <section className="card">
      <div className="choice-row" role="group" aria-label="Tipo di timer">
        <Choice on={cfg.kind === 'timer'} onClick={() => set({ kind: 'timer' })}>Timer</Choice>
        <Choice on={cfg.kind === 'pomo'} onClick={() => set({ kind: 'pomo' })}>Pomodoro</Choice>
      </div>
      {cfg.kind === 'timer' ? (
        <>
          <div className="choice-row" role="group" aria-label="Durate pronte">
            {PRESETS.map((m) => (
              <Choice key={m} on={cfg.min === m} onClick={() => set({ min: m })}>{m}′</Choice>
            ))}
          </div>
          <Stepper label="Minuti" value={cfg.min} max={180} onChange={(min) => set({ min })} />
        </>
      ) : (
        <>
          <Stepper label="Lavoro (minuti)" value={cfg.work} max={180} step={5} onChange={(work) => set({ work })} />
          <Stepper label="Pausa (minuti)" value={cfg.rest} max={180} onChange={(rest) => set({ rest })} />
          <Stepper label="Cicli" value={cfg.rounds} max={8} onChange={(rounds) => set({ rounds })} />
        </>
      )}
      <button className="primary" onClick={start}>
        Avvia
      </button>
      <p className="hint">Alla fine il display lampeggia: un tocco breve sul cuore toglie l’avviso.</p>
    </section>
  )
}

function Choice({ on, onClick, children }: { on: boolean; onClick: () => void; children: ReactNode }) {
  return (
    <button className={'choice' + (on ? ' active' : '')} aria-pressed={on} onClick={onClick}>
      {children}
    </button>
  )
}

// step 5: 1, 5, 10, 15... (si resta sui multipli)
function Stepper({ label, value, max, step = 1, onChange }: { label: string; value: number; max: number; step?: number; onChange: (n: number) => void }) {
  const down = Math.max(1, (Math.ceil(value / step) - 1) * step)
  const up = Math.min(max, (Math.floor(value / step) + 1) * step)
  return (
    <div className="stepper" role="group" aria-label={label}>
      <span>{label}</span>
      <button aria-label={`${label}: meno`} disabled={value <= 1} onClick={() => onChange(down)}>−</button>
      <output>{value}</output>
      <button aria-label={`${label}: più`} disabled={value >= max} onClick={() => onChange(up)}>+</button>
    </div>
  )
}
