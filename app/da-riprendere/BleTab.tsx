import { useEffect, useRef, useState } from 'react'
import { bleSupported, LampLink, wifiReason, type BleStatus, type Network } from './ble'
import type { LogItem } from './protocol'
import { LogList } from './LogList'
import { signal } from './time'

const WIFI_LABEL = { none: 'non configurato', connecting: 'connessione…', ok: 'connesso', fail: 'non riesce a collegarsi' } as const

// Lampada vicina, via Bluetooth: configurazione WiFi, stato, registro, invio di un segnale.
export function BleTab({ now }: { now: number }) {
  const link = useRef<LampLink | null>(null)
  const [state, setState] = useState<'idle' | 'connecting' | 'connected'>('idle')
  const [err, setErr] = useState('')
  const [status, setStatus] = useState<BleStatus | null>(null)
  const [log, setLog] = useState<LogItem[]>([])
  const [nets, setNets] = useState<Network[] | null>(null)
  const [scanning, setScanning] = useState(false)
  const [chosen, setChosen] = useState<Network | null>(null)
  const [pass, setPass] = useState('')
  const [sent, setSent] = useState<'' | 'ok' | 'fail'>('')

  useEffect(() => () => link.current?.disconnect(), [])

  if (!bleSupported())
    return (
      <section className="card">
        <h2>Bluetooth non disponibile</h2>
        <p className="hint">
          Safari, Chrome e gli altri browser per iPhone non supportano il Bluetooth. Installa <b>Bluefy</b> (gratis
          sull'App Store) e apri questa pagina da lì. Su Mac e Android va bene Chrome.
        </p>
      </section>
    )

  const connect = async () => {
    setErr('')
    setState('connecting')
    const l = new LampLink()
    l.onEvent = (e) => {
      if (e.t === 'status') setStatus(e)
      else if (e.t === 'log') setLog(e.items)
      else if (e.t === 'scan') {
        setNets(e.nets)
        setScanning(false)
      } else if (e.t === 'sent') {
        setSent(e.ok ? 'ok' : 'fail')
        setTimeout(() => setSent(''), 2000)
      }
    }
    l.onDisconnect = () => {
      setState('idle')
      setStatus(null)
      setNets(null)
    }
    try {
      await l.connect()
      link.current = l
      setState('connected')
    } catch (e) {
      setState('idle')
      const msg = (e as Error).message
      if (!/cancel/i.test(msg)) setErr(msg)
    }
  }

  if (state !== 'connected' || !status)
    return (
      <section className="ble-start">
        <p className="hint center">Avvicinati alla lampada e accendila.</p>
        <button className="primary" disabled={state === 'connecting'} onClick={connect}>
          {state === 'connecting' ? 'Collegamento…' : 'Cerca una lampada'}
        </button>
        {err && <p className="hint warn center">{err}</p>}
      </section>
    )

  const l = link.current!
  const scan = () => {
    setScanning(true)
    setNets(null)
    l.send({ cmd: 'scan' })
  }
  const joinWifi = () => {
    if (!chosen) return
    l.send({ cmd: 'wifi', ssid: chosen.s, pass })
    setChosen(null)
    setPass('')
    setNets(null)
  }
  const reason = status.wifi === 'fail' ? wifiReason(status.reason) : ''

  return (
    <>
      <section className="card">
        <div className="row">
          <h2>{status.name}</h2>
          <button className="ghost" onClick={() => l.disconnect()}>
            Scollega
          </button>
        </div>
        <dl className="facts">
          <dt>WiFi</dt>
          <dd className={status.wifi === 'ok' ? 'good' : status.wifi === 'fail' ? 'bad' : ''}>
            {WIFI_LABEL[status.wifi]}
            {status.ssid && ` a “${status.ssid}”`}
            {reason && ` (${reason})`}
            {status.wifi === 'ok' && ` · ${signal(status.rssi)}`}
          </dd>
          <dt>Server</dt>
          <dd className={status.mqtt ? 'good' : ''}>
            {status.mqtt ? `connessa · ${status.peers} ${status.peers === 1 ? 'altra lampada' : 'altre lampade'} online` : 'non connessa'}
          </dd>
        </dl>
        <button className="primary" disabled={!status.mqtt} onClick={() => l.send({ cmd: 'touch' })}>
          {sent === 'ok' ? 'Segnale inviato!' : sent === 'fail' ? 'Non inviato' : 'Invia un segnale da questa lampada'}
        </button>
      </section>

      <section className="card">
        <div className="row">
          <h2>Rete WiFi</h2>
          <button className="ghost" disabled={scanning} onClick={scan}>
            {scanning ? 'Cerco…' : 'Cerca reti'}
          </button>
        </div>
        {nets && !chosen && (
          <ul className="nets">
            {nets.length === 0 && <li className="empty">Nessuna rete trovata</li>}
            {nets.map((n) => (
              <li key={n.s}>
                <button onClick={() => setChosen(n)}>
                  <span>{n.s}</span>
                  <span className="hint">
                    {n.l ? '🔒 ' : ''}
                    {signal(n.r).replace('segnale ', '')}
                  </span>
                </button>
              </li>
            ))}
          </ul>
        )}
        {chosen && (
          <>
            <p>
              Rete: <b>{chosen.s}</b>
            </p>
            {chosen.l && (
              <label>
                Password
                <input type="password" autoFocus value={pass} onChange={(e) => setPass(e.target.value)} />
              </label>
            )}
            <button className="primary" disabled={chosen.l && pass.length < 8} onClick={joinWifi}>
              Collega la lampada
            </button>
            <button className="ghost" onClick={() => setChosen(null)}>
              Annulla
            </button>
          </>
        )}
        {status.ssid && !chosen && (
          <button className="danger" onClick={() => l.send({ cmd: 'forget' })}>
            Dimentica il WiFi
          </button>
        )}
      </section>

      <section>
        <h2 className="section-title">Ultimi segnali</h2>
        <LogList items={log} now={now} />
        {!status.clock && log.length > 0 && <p className="hint">L'orologio della lampada si sincronizza quando è online.</p>}
      </section>
    </>
  )
}
