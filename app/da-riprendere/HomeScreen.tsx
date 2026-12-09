import { useEffect, useState } from 'react'
import type { Settings } from './settings'
import { useLamps, type Lamp } from './useLamps'
import { timeAgo } from './time'
import { LampSheet } from './LampSheet'
import { BleTab } from './BleTab'

const CONN_LABEL = { connecting: 'connessione…', online: 'connesso', offline: 'offline', error: 'errore' } as const

export function HomeScreen({ settings, onEditSettings }: { settings: Settings; onEditSettings: () => void }) {
  const { conn, error, lamps, incoming, clearIncoming, sendTouch, configureLamp, forgetLamp } = useLamps(settings)
  const [tab, setTab] = useState<'lamps' | 'ble'>('lamps')
  const [now, setNow] = useState(() => Date.now() / 1000)
  const [justSent, setJustSent] = useState(false)
  const [editing, setEditing] = useState<string | null>(null)

  useEffect(() => {
    const t = setInterval(() => setNow(Date.now() / 1000), 20_000)
    return () => clearInterval(t)
  }, [])

  // il lampeggio del segnale ricevuto dura quanto sulla lampada
  useEffect(() => {
    if (!incoming) return
    const t = setTimeout(clearIncoming, 5000)
    return () => clearTimeout(t)
  }, [incoming, clearIncoming])

  const all = Object.values(lamps)
  const realLamps = all
    .filter((l) => l.isLamp)
    .sort((a, b) => Number(b.online) - Number(a.online) || a.name.localeCompare(b.name))
  const onlineCount = realLamps.filter((l) => l.online).length
  // chi ha mandato l'ultimo segnale (lampada o telefono), escluso questo telefono
  const last: Lamp | undefined = all
    .filter((l) => l.id !== settings.appId && l.lastTouch)
    .sort((a, b) => b.lastTouch - a.lastTouch)[0]

  const touch = () => {
    if (sendTouch()) {
      setJustSent(true)
      setTimeout(() => setJustSent(false), 1800)
      navigator.vibrate?.(40)
    }
  }
  const editingLamp = editing ? lamps[editing] : undefined

  return (
    <main className="screen home">
      <header className="topbar">
        <div>
          <h1>Lampade</h1>
          <p className={`status ${conn}`} title={error}>
            <span className="dot" /> {CONN_LABEL[conn]}
            {conn === 'online' && ` · ${onlineCount} ${onlineCount === 1 ? 'lampada accesa' : 'lampade accese'}`}
          </p>
        </div>
        <button className="ghost icon" aria-label="Impostazioni" onClick={onEditSettings}>
          ⚙︎
        </button>
      </header>

      <nav className="tabs">
        <button className={tab === 'lamps' ? 'active' : ''} onClick={() => setTab('lamps')}>
          Via internet
        </button>
        <button className={tab === 'ble' ? 'active' : ''} onClick={() => setTab('ble')}>
          Bluetooth
        </button>
      </nav>

      {tab === 'ble' ? (
        <BleTab now={now} />
      ) : (
        <>
          <section className="hero">
            <button className={'touch' + (justSent ? ' sent' : '')} disabled={conn !== 'online'} onClick={touch}>
              <span className="heart">♥</span>
            </button>
            <p className="hero-label">
              {justSent ? 'Segnale inviato!' : conn === 'online' ? 'Tocca per mandare un segnale' : 'In attesa della connessione…'}
            </p>
            <p className="last">
              {last ? (
                <>
                  Ultimo segnale da <b>{last.name}</b>, {timeAgo(last.lastTouch, now)}
                </>
              ) : (
                'Nessun segnale ricevuto, per ora'
              )}
            </p>
          </section>

          <section>
            <h2 className="section-title">Lampade</h2>
            {realLamps.length === 0 && (
              <p className="empty">
                {conn === 'online'
                  ? 'Nessuna lampada online. Collegane una dalla scheda Bluetooth.'
                  : '…'}
              </p>
            )}
            <ul className="lamps">
              {realLamps.map((l) => (
                <li key={l.id}>
                  <button className="lamp" onClick={() => setEditing(l.id)}>
                    <span className={'bulb' + (l.online ? ' on' : '')} />
                    <span className="lamp-text">
                      <span className="lamp-name">{l.name}</span>
                      <span className="lamp-sub">
                        {l.online ? 'accesa' : 'spenta'} · ultimo tocco {timeAgo(l.lastTouch, now)}
                      </span>
                    </span>
                    <span className="chev">›</span>
                  </button>
                </li>
              ))}
            </ul>
          </section>
        </>
      )}

      {editingLamp && (
        <LampSheet
          lamp={editingLamp}
          now={now}
          onClose={() => setEditing(null)}
          onSave={(patch) => configureLamp(editingLamp.id, patch)}
          onForget={() => {
            forgetLamp(editingLamp.id)
            setEditing(null)
          }}
        />
      )}

      {incoming && (
        <div className="incoming" onClick={clearIncoming}>
          <span className="heart big">♥</span>
          <p className="incoming-name">{incoming.name}</p>
          <p>ti pensa</p>
        </div>
      )}
    </main>
  )
}
