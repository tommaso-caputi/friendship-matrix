import { useEffect, useState } from 'react'
import type { NightInfo, NightSettings } from './ble'

const toTime = (m: number) => `${String(Math.floor(m / 60)).padStart(2, '0')}:${String(m % 60).padStart(2, '0')}`
const toMinutes = (s: string) => {
  const m = s.match(/^(\d\d):(\d\d)/)
  return m ? +m[1] * 60 + +m[2] : null // campo svuotato: non cambio niente
}

// Modalita' notte: fascia oraria in cui il display abbassa o spegne i LED. L'ora la controlla il display.
export function NightCard({ night, clock, onChange }: { night: NightInfo; clock: boolean; onChange: (n: Partial<NightSettings>) => void }) {
  return (
    <section className="card">
      <label className="switch-row">
        <span>Modalità notte</span>
        <input type="checkbox" role="switch" checked={night.on} onChange={(e) => onChange({ on: e.target.checked })} />
      </label>
      {night.on && (
        <>
          <div className="time-row">
            <TimeField label="Dalle" value={night.from} onSave={(from) => onChange({ from })} />
            <TimeField label="Alle" value={night.to} onSave={(to) => onChange({ to })} />
          </div>
          <div className="choice-row" role="group" aria-label="Di notte i LED sono">
            <button className={'choice' + (night.off ? '' : ' active')} aria-pressed={!night.off} onClick={() => onChange({ off: false })}>
              LED al minimo
            </button>
            <button className={'choice' + (night.off ? ' active' : '')} aria-pressed={night.off} onClick={() => onChange({ off: true })}>
              LED spenti
            </button>
          </div>
          <p className={'hint' + (night.from === night.to || !clock ? ' warn' : '')}>
            {night.from === night.to
              ? 'Inizio e fine sono uguali: scegli due orari diversi.'
              : !clock
                ? 'Parte quando il display sa che ore sono: deve collegarsi a internet.'
                : night.off
                  ? 'Segnali e messaggi si vedono lo stesso, al minimo. Un tocco lungo sul cuore riaccende i LED fino a fine notte.'
                  : 'Anche segnali e messaggi si vedono al minimo.'}
          </p>
        </>
      )}
    </section>
  )
}

// Salva quando esci dal campo: mentre scegli l'ora il valore cambia di continuo.
function TimeField({ label, value, onSave }: { label: string; value: number; onSave: (m: number) => void }) {
  const [draft, setDraft] = useState(toTime(value))
  useEffect(() => setDraft(toTime(value)), [value])
  const save = () => {
    const m = toMinutes(draft)
    if (m === null) setDraft(toTime(value))
    else if (m !== value) onSave(m)
  }
  return (
    <label>
      {label}
      <input type="time" value={draft} onChange={(e) => setDraft(e.target.value)} onBlur={save} />
    </label>
  )
}
