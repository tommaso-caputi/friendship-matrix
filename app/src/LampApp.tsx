import { useEffect, useState, type ReactNode } from 'react'
import { bleSupported, wifiReason, type BleStatus, type MatrixSettings } from './ble'
import { useLampBle } from './useLampBle'
import { BluetoothIcon, GearIcon, GameIcon, HelpIcon, HomeIcon, ListIcon, MatrixIcon, PencilIcon, WifiBadge } from './icons'
import { HelpSheet } from './HelpSheet'
import { SettingsSheet } from './SettingsSheet'
import { ConfirmDialog } from './ConfirmDialog'
import { LogList } from './LogList'
import { IncomingAnimation } from './IncomingAnimation'
import { liveBright, MatrixPreview, MatrixTab, useLiveCols } from './MatrixCard'
import { DrawTab } from './DrawTab'
import { GameTab } from './GameTab'

type Tab = 'home' | 'matrix' | 'draw' | 'game' | 'log'
const TABS: { id: Tab; label: string; icon: ReactNode }[] = [
  { id: 'home', label: 'Home', icon: <HomeIcon /> },
  { id: 'matrix', label: 'Display', icon: <MatrixIcon /> },
  { id: 'draw', label: 'Disegna', icon: <PencilIcon /> },
  { id: 'game', label: 'Gioca', icon: <GameIcon /> },
  { id: 'log', label: 'Registro', icon: <ListIcon /> },
]
const SEEN_KEY = 'friendship-matrix/log-seen' // ultimo segnale ricevuto gia' visto nel registro

export function LampApp() {
  const ble = useLampBle()
  const [settingsOpen, setSettingsOpen] = useState(false)
  const [confirmBt, setConfirmBt] = useState(false)
  const [helpOpen, setHelpOpen] = useState(false)
  const [tab, setTab] = useState<Tab>('home')
  const [seen, setSeen] = useState(() => Number(localStorage.getItem(SEEN_KEY) ?? 0))
  const [now, setNow] = useState(() => Date.now() / 1000)
  const connected = ble.state === 'connected' && !!ble.status
  const st = ble.status

  // aggiorna i "x min fa" del registro
  useEffect(() => {
    const t = setInterval(() => setNow(Date.now() / 1000), 20_000)
    return () => clearInterval(t)
  }, [])

  // segnali ricevuti non ancora visti: pallino sulla scheda Registro
  const newest = ble.log.reduce((m, e) => (e.d === 'in' && e.ts > m ? e.ts : m), 0)
  const unseen = tab === 'log' ? 0 : ble.log.filter((e) => e.d === 'in' && e.ts > seen).length
  useEffect(() => {
    if (tab !== 'log' || newest <= seen) return
    setSeen(newest)
    localStorage.setItem(SEEN_KEY, String(newest))
  }, [tab, newest, seen])

  // cambiando scheda riparto dall'alto
  const go = (t: Tab) => {
    setTab(t)
    window.scrollTo({ top: 0 })
  }

  // icona Bluetooth: collegata -> chiedo se scollegare; scollegata -> apro la scelta della matrice
  const onBtBadge = () => (connected ? setConfirmBt(true) : ble.connect())
  const title = !connected || tab === 'home' ? (st?.name ?? 'Display') : TABS.find((t) => t.id === tab)!.label

  return (
    <main className={'screen' + (connected ? ' with-tabs' : '')}>
      <header className="lamp-header">
        <div className="header-row">
          <p className="subtitle">{headline(ble.state, connected, tab, st?.name)}</p>
          <div className="badges">
            <button className="badge" aria-label="Come si usa" title="Come si usa" onClick={() => setHelpOpen(true)}>
              <HelpIcon />
            </button>
            {connected && <WifiBadge wifi={st!.wifi} ssid={st!.ssid} />}
            <BluetoothIcon on={connected} onClick={onBtBadge} disabled={ble.state !== 'idle' && !connected} />
            {connected && (
              <button className="badge" aria-label="Impostazioni" onClick={() => setSettingsOpen(true)}>
                <GearIcon />
              </button>
            )}
          </div>
        </div>
        <h1 className={connected ? '' : 'center'}>{title}</h1>
      </header>

      {!bleSupported() ? (
        <section className="card">
          <h2>Bluetooth non disponibile</h2>
          <p className="hint">
            Safari, Chrome e gli altri browser per iPhone non supportano il Bluetooth. Apri questa pagina con <b>Bluefy</b>{' '}
            (gratis sull'App Store). Su Mac e Android va bene Chrome.
          </p>
        </section>
      ) : ble.state === 'restarting' || ble.state === 'auto' || (ble.state === 'connected' && !st) ? (
        <section className="card center-card">
          <div className="spinner" />
          <h2>
            {ble.state === 'restarting'
              ? 'Il display si sta riavviando'
              : ble.state === 'auto'
                ? `Mi collego a “${ble.remembered?.name}”…`
                : 'Leggo lo stato del display…'}
          </h2>
          {ble.state === 'restarting' && <p className="hint">Mi ricollego da solo appena è pronta…</p>}
          {ble.state === 'auto' && <p className="hint">È il display che hai usato l'ultima volta.</p>}
        </section>
      ) : !connected ? (
        <section className="connect">
          <button className="primary" disabled={ble.state === 'connecting'} onClick={ble.connect}>
            {ble.state === 'connecting' ? 'Collegamento…' : 'Collegati al display'}
          </button>
          {ble.error && <p className="hint warn center">{ble.error}</p>}
        </section>
      ) : (
        <>
          {tab === 'home' && (
            <>
              <WifiHint status={st!} onSettings={() => setSettingsOpen(true)} />

              <section className="hero">
                <button className={'touch' + (ble.sent === 'ok' ? ' sent' : '')} disabled={!st!.mqtt || ble.sent === 'sending'} onClick={ble.sendSignal}>
                  <span className="heart">♥</span>
                </button>
                <p className="hero-label">{signalLabel(ble.sent, st!)}</p>
                <p className="last">{peersLabel(st!)}</p>
                {st!.mqtt && !!st!.online?.length && (
                  <ul className="online-list" aria-label="Chi è online">
                    {[...st!.online].sort((a, b) => a.localeCompare(b, 'it')).map((n, i) => (
                      <li key={n + i}>
                        <span className="dot" />
                        {n}
                      </li>
                    ))}
                  </ul>
                )}
              </section>

              {st!.mx && <NowShowing mx={st!.mx} onOpen={() => go('matrix')} />}
            </>
          )}

          {tab === 'matrix' &&
            (st!.mx ? (
              <MatrixTab
                mx={st!.mx}
                onChange={ble.setMatrix}
                status={st!}
                sent={ble.msgSent}
                sentKind={ble.msgKind}
                onSend={ble.sendMessage}
                onOpenDraw={() => go('draw')}
                onTimer={ble.setTimer}
              />
            ) : (
              <OldFirmware />
            ))}

          {tab === 'draw' &&
            (st!.mx ? (
              <DrawTab mx={st!.mx} onChange={ble.setMatrix} status={st!} sent={ble.msgSent} sentKind={ble.msgKind} onSend={ble.sendMessage} />
            ) : (
              <OldFirmware />
            ))}

          {tab === 'game' && (st!.mx?.games ? <GameTab games={st!.mx.games} status={st!} onGame={ble.playGame} /> : <OldFirmware />)}

          {tab === 'log' && (
            <section>
              <LogList items={ble.log} now={now} />
              {!st!.clock && ble.log.length > 0 && <p className="hint">Gli orari compaiono quando il display è online.</p>}
            </section>
          )}

          <nav className="tabbar" aria-label="Schede">
            {TABS.map((t) => (
              <button key={t.id} className={tab === t.id ? 'active' : ''} aria-current={tab === t.id ? 'page' : undefined} onClick={() => go(t.id)}>
                <span className="tab-icon">
                  {t.icon}
                  {t.id === 'log' && unseen > 0 && <span className="tab-dot">{unseen}</span>}
                </span>
                {t.label}
              </button>
            ))}
          </nav>
        </>
      )}

      {settingsOpen && connected && (
        <SettingsSheet
          currentName={st!.name}
          onRename={ble.rename}
          currentSsid={st!.ssid}
          nets={ble.nets}
          scanning={ble.scanning}
          onScan={ble.scan}
          onClose={() => setSettingsOpen(false)}
          onSave={(ssid, pass) => {
            ble.saveWifi(ssid, pass)
            setSettingsOpen(false)
          }}
        />
      )}

      {helpOpen && <HelpSheet connected={connected} onClose={() => setHelpOpen(false)} />}

      {ble.incoming && (
        <IncomingAnimation
          key={ble.incoming.at}
          name={ble.incoming.name}
          text={ble.incoming.text}
          draw={ble.incoming.draw}
          together={ble.incoming.together}
          onDone={ble.clearIncoming}
        />
      )}

      {confirmBt && connected && (
        <ConfirmDialog
          title="Scollegare il Bluetooth?"
          message="L'app si scollega dal display. Il display continua a funzionare; per ricollegarti tocca l'icona del Bluetooth."
          confirm="Scollega"
          danger
          onCancel={() => setConfirmBt(false)}
          onConfirm={() => {
            ble.disconnect()
            setConfirmBt(false)
          }}
        />
      )}
    </main>
  )
}

// In Home: cosa mostra adesso la matrice (anteprima dal vivo); toccandola si va alla scheda Matrice.
function NowShowing({ mx, onOpen }: { mx: MatrixSettings; onOpen: () => void }) {
  const cols = useLiveCols(mx)
  return (
    <button className="card now-showing" onClick={onOpen}>
      <span className="section-title">Sul tuo display</span>
      <MatrixPreview cols={cols} bright={liveBright(mx)} />
    </button>
  )
}

function OldFirmware() {
  return (
    <section className="card">
      <p className="hint">Questo display ha un firmware vecchio senza queste impostazioni: aggiornalo.</p>
    </section>
  )
}

function headline(state: string, connected: boolean, tab: Tab, name?: string) {
  if (connected) return tab === 'home' ? 'collegato' : (name ?? '')
  if (state === 'restarting') return 'riavvio in corso'
  if (state === 'connecting' || state === 'auto') return 'collegamento…'
  return ''
}

function signalLabel(sent: string, st: BleStatus) {
  if (sent === 'sending') return 'Invio…'
  if (sent === 'ok') return 'Segnale inviato!'
  if (sent === 'fail') return 'Segnale non inviato'
  if (!st.mqtt) return 'Serve la connessione a internet'
  return 'Tocca per mandare un segnale'
}

function peersLabel(st: BleStatus) {
  if (!st.mqtt) return st.wifi === 'ok' ? 'Connessione al server in corso…' : 'Il display non è connesso al WiFi'
  if (st.peers === 0) return 'Nessun amico online in questo momento'
  // i nomi arrivano solo dai firmware aggiornati: senza nomi resta il conteggio
  if (!st.online?.length) return `${st.peers} ${st.peers === 1 ? 'amico online' : 'amici online'}`
  return st.peers === 1 ? 'Online adesso:' : `${st.peers} amici online:`
}

// Riga di avviso solo quando il WiFi non va: quando va, basta l'icona in alto.
function WifiHint({ status, onSettings }: { status: BleStatus; onSettings: () => void }) {
  if (status.wifi === 'ok') return null
  const text =
    status.wifi === 'connecting'
      ? `Connessione a “${status.ssid}”…`
      : status.wifi === 'fail'
        ? `Non riesce a collegarsi a “${status.ssid}” (${wifiReason(status.reason) || 'errore'})`
        : 'Il display non ha un WiFi configurato.'
  return (
    <section className={`card notice ${status.wifi}`}>
      <p>{text}</p>
      {status.wifi !== 'connecting' && (
        <button className="ghost left" onClick={onSettings}>
          Apri le impostazioni WiFi
        </button>
      )}
    </section>
  )
}
