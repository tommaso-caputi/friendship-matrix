import { useState } from 'react'
import { DEFAULTS, makeSetupLink, type Settings } from './settings'
import { randomId } from './protocol'

type Props = {
  initial: Partial<Settings>
  onSave: (s: Settings) => void
  onCancel?: () => void
}

export function SetupScreen({ initial, onSave, onCancel }: Props) {
  const [s, setS] = useState<Settings>({ ...DEFAULTS, appId: randomId(), ...initial } as Settings)
  const [copied, setCopied] = useState(false)
  const set = <K extends keyof Settings>(k: K, v: Settings[K]) => setS((p) => ({ ...p, [k]: v }))

  const valid = s.myName.trim() && /^wss?:\/\//.test(s.brokerUrl)

  const share = async () => {
    const link = makeSetupLink(s)
    if (navigator.share) {
      await navigator.share({ title: 'Configura la lampada', url: link }).catch(() => {})
    } else {
      await navigator.clipboard.writeText(link)
      setCopied(true)
      setTimeout(() => setCopied(false), 2000)
    }
  }

  return (
    <main className="screen setup">
      <header className="topbar">
        <h1>{onCancel ? 'Impostazioni' : 'Benvenuto'}</h1>
        {onCancel && (
          <button className="ghost" onClick={onCancel}>
            Chiudi
          </button>
        )}
      </header>

      <section className="card">
        <h2>Tu</h2>
        <label>
          Il tuo nome
          <input value={s.myName} maxLength={23} placeholder="es. Tommaso" onChange={(e) => set('myName', e.target.value)} />
        </label>
        <p className="hint">Così ti vedono le lampade quando mandi un segnale dal telefono.</p>
      </section>

      <details className="card">
        <summary>Server (avanzate)</summary>
        <label>
          Indirizzo del broker
          <input value={s.brokerUrl} autoCapitalize="off" onChange={(e) => set('brokerUrl', e.target.value.trim())} />
        </label>
        <label>
          Utente
          <input value={s.username} autoCapitalize="off" onChange={(e) => set('username', e.target.value)} />
        </label>
        <label>
          Password
          <input type="password" value={s.password} onChange={(e) => set('password', e.target.value)} />
        </label>
      </details>

      <button className="primary" disabled={!valid} onClick={() => onSave({ ...s, myName: s.myName.trim() })}>
        Salva
      </button>

      {valid && (
        <button className="secondary" onClick={share}>
          {copied ? 'Link copiato!' : 'Condividi la configurazione'}
        </button>
      )}
      {valid && <p className="hint center">Il link contiene i dati e la password del server: mandalo solo a chi ha una lampada.</p>}
    </main>
  )
}
