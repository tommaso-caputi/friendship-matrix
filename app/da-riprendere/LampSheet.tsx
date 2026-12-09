import { useState } from 'react'
import type { Lamp } from './useLamps'
import type { SetPayload } from './protocol'
import { LogList } from './LogList'
import { signal } from './time'

type Props = {
  lamp: Lamp
  now: number
  onClose: () => void
  onSave: (patch: SetPayload) => boolean
  onForget: () => void
}

// Dettaglio di una lampada vista via internet: stato, registro, nome.
export function LampSheet({ lamp, now, onClose, onSave, onForget }: Props) {
  const [name, setName] = useState(lamp.name)
  const [status, setStatus] = useState('')

  const save = () => {
    if (!onSave({ name: name.trim() })) return setStatus('Non connesso')
    // la lampada applica il comando solo se e' accesa; altrimenti lo perde
    setStatus(lamp.online ? 'Inviato' : 'La lampada è spenta: riprova quando è accesa')
  }

  return (
    <div className="sheet-backdrop" onClick={onClose}>
      <div className="sheet" onClick={(e) => e.stopPropagation()}>
        <div className="grabber" />
        <h2>{lamp.name}</h2>

        <dl className="facts">
          <dt>Stato</dt>
          <dd className={lamp.online ? 'good' : 'bad'}>{lamp.online ? 'accesa e connessa' : 'spenta o senza internet'}</dd>
          {lamp.status && (
            <>
              <dt>WiFi</dt>
              <dd>
                {lamp.status.ssid} · {signal(lamp.status.rssi)}
              </dd>
            </>
          )}
          <dt>id</dt>
          <dd>{lamp.id}</dd>
        </dl>

        <h3 className="section-title">Ultimi segnali</h3>
        <LogList items={lamp.log} now={now} />

        <label>
          Nome
          <input value={name} maxLength={23} onChange={(e) => setName(e.target.value)} />
        </label>
        <button className="secondary" disabled={!name.trim() || name.trim() === lamp.name} onClick={save}>
          Rinomina
        </button>
        {status && <p className="hint center">{status}</p>}

        {!lamp.online && (
          <button className="danger" onClick={onForget}>
            Dimentica questa lampada
          </button>
        )}
      </div>
    </div>
  )
}
