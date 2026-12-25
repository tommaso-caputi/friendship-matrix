import { useCallback, useEffect, useRef, useState } from 'react'
import {
  findRemembered,
  LampLink,
  rememberDevice,
  rememberedDevice,
  waitUntilNearby,
  withTimeout,
  type BleStatus,
  type GameCommand,
  type MatrixPatch,
  type Network,
  type TimerCommand,
  type LogItem,
} from './ble'

// auto = sto cercando da solo l'ultima matrice usata
export type BleState = 'idle' | 'auto' | 'connecting' | 'connected' | 'restarting'

const RECONNECT_EVERY_MS = 2500
const RECONNECT_FOR_MS = 40_000 // il riavvio + la connessione al WiFi richiedono qualche secondo
const AUTO_LISTEN_MS = 8000 // quanto aspetto che l'ultima matrice si faccia sentire
const CONNECT_TIMEOUT_MS = 10_000

// Stato del collegamento Bluetooth con una matrice.
export function useLampBle() {
  const link = useRef<LampLink | null>(null)
  const restarting = useRef(false)
  const [state, setState] = useState<BleState>(() => (rememberedDevice() ? 'auto' : 'idle'))
  const [status, setStatus] = useState<BleStatus | null>(null)
  const [error, setError] = useState('')
  const [nets, setNets] = useState<Network[] | null>(null)
  const [scanning, setScanning] = useState(false)
  const [log, setLog] = useState<LogItem[]>([])
  const [sent, setSent] = useState<'' | 'sending' | 'ok' | 'fail'>('')
  const [msgSent, setMsgSent] = useState<'' | 'sending' | 'ok' | 'fail'>('')
  const [msgKind, setMsgKind] = useState<'text' | 'draw'>('text') // cosa ho mandato per ultimo
  const [incoming, setIncoming] = useState<{ name: string; text?: string; draw?: string; together?: boolean; at: number } | null>(null)

  // Dopo il riavvio la matrice torna visibile in pochi secondi: provo a ricollegarmi da solo.
  const reconnectLoop = useCallback(async (l: LampLink) => {
    const until = Date.now() + RECONNECT_FOR_MS
    while (Date.now() < until && link.current === l) {
      await new Promise((r) => setTimeout(r, RECONNECT_EVERY_MS))
      try {
        await withTimeout(l.connect(), CONNECT_TIMEOUT_MS)
        restarting.current = false
        setState('connected')
        return
      } catch {
        /* non ancora pronta, riprovo */
      }
    }
    if (link.current !== l) return
    restarting.current = false
    setState('idle')
    setError('Il display non risponde. Controlla che sia acceso e premi “Collegati al display”.')
  }, [])

  const attach = useCallback(
    (l: LampLink) => {
      l.onEvent = (e) => {
        if (e.t === 'status') {
          if (e.mx?.timer) e.mx.timer.at = Date.now() // da qui il conto alla rovescia lo fa l'app
          setStatus(e)
        }
        else if (e.t === 'log') setLog(e.items)
        else if (e.t === 'run')
          setStatus((s) => (s?.mx?.games ? { ...s, mx: { ...s.mx, games: { ...s.mx.games, state: 'run' } } } : s))
        else if (e.t === 'incoming') {
          setIncoming({ name: e.n, text: e.m, draw: e.d, together: e.b, at: Date.now() })
          navigator.vibrate?.([80, 60, 80])
        }
        else if (e.t === 'msgsent') {
          setMsgSent(e.ok ? 'ok' : 'fail')
          setTimeout(() => setMsgSent(''), 2500)
        }
        else if (e.t === 'sent') {
          setSent(e.ok ? 'ok' : 'fail')
          setTimeout(() => setSent(''), 2000)
        } else if (e.t === 'scan') {
          setNets(e.nets)
          setScanning(false)
        } else if (e.t === 'saved') {
          restarting.current = true
          setState('restarting')
        }
      }
      l.onDisconnect = () => {
        setStatus(null)
        setNets(null)
        setScanning(false)
        if (link.current !== l) return // scollegata da me
        if (restarting.current) reconnectLoop(l)
        else setState('idle')
      }
      link.current = l
    },
    [reconnectLoop],
  )

  // Collegamento automatico all'ultima matrice usata, all'apertura dell'app.
  useEffect(() => {
    if (!rememberedDevice()) return
    let cancelled = false
    ;(async () => {
      const name = rememberedDevice()!.name
      try {
        const device = await findRemembered()
        if (!device) throw new Error('unknown')
        if (!(await waitUntilNearby(device, AUTO_LISTEN_MS))) throw new Error('far')
        if (cancelled) return
        const l = LampLink.from(device)
        attach(l)
        await withTimeout(l.connect(), CONNECT_TIMEOUT_MS)
        if (!cancelled) setState('connected')
      } catch {
        if (cancelled) return
        link.current = null
        setState('idle')
        setError(`Non trovo “${name}”. Premi il pulsante per scegliere il display.`)
      }
    })()
    return () => {
      cancelled = true
    }
  }, [attach])

  // Finestra di scelta del browser (serve un tocco dell'utente: non si puo' aprire da sola).
  const connect = useCallback(async () => {
    setError('')
    setState('connecting')
    try {
      const l = await LampLink.pick()
      attach(l)
      await withTimeout(l.connect(), CONNECT_TIMEOUT_MS)
      rememberDevice(l.device)
      setState('connected')
    } catch (e) {
      link.current = null
      setState('idle')
      const msg = (e as Error).message
      if (/cancel/i.test(msg)) return // "annulla" nella finestra non e' un errore
      setError(msg === 'timeout' ? 'Il display non risponde. Riprova.' : msg)
    }
  }, [attach])

  const disconnect = useCallback(() => {
    const l = link.current
    link.current = null
    restarting.current = false
    l?.disconnect()
    setState('idle')
  }, [])

  const scan = useCallback(() => {
    setScanning(true)
    setNets(null)
    link.current?.send({ cmd: 'scan' })
  }, [])

  // La matrice manda un segnale alle altre, come se l'avessi toccata.
  const sendSignal = useCallback(() => {
    setSent('sending')
    link.current?.send({ cmd: 'touch' })
  }, [])

  // Messaggio (testo o disegno) a tutte le altre matrici: lo pubblica la matrice collegata, risponde "msgsent".
  const sendMessage = useCallback((m: { text: string } | { draw: string }) => {
    setMsgKind('draw' in m ? 'draw' : 'text')
    setMsgSent('sending')
    link.current?.send({ cmd: 'msg', ...m })
  }, [])

  // Manda le credenziali: la matrice le salva, risponde "saved" e si riavvia.
  const saveWifi = useCallback((ssid: string, pass: string) => {
    link.current?.send({ cmd: 'wifi', ssid, pass })
  }, [])

  // Nuovo nome: la matrice lo salva, lo annuncia alle altre e risponde con lo stato aggiornato.
  const rename = useCallback((name: string) => {
    link.current?.send({ cmd: 'config', name })
  }, [])

  // Matrice: mando solo i campi cambiati e li mostro subito; la matrice conferma con lo stato.
  const setMatrix = useCallback((patch: MatrixPatch) => {
    setStatus((s) => {
      if (!s?.mx) return s
      const { night, ...rest } = patch
      const mx = { ...s.mx, ...rest }
      if (mx.night) mx.night = { ...mx.night, ...night, ...(patch.mode ? { blank: false } : {}) } // scegliere una modalita' riaccende i LED
      if (patch.mode && mx.timer) mx.timer = { ...mx.timer, shown: false } // come il firmware: la modalita' copre il timer
      return { ...s, mx }
    })
    link.current?.send({ cmd: 'matrix', ...patch })
  }, [])

  // Timer: lo tiene il display, che risponde subito con lo stato aggiornato.
  const setTimer = useCallback((c: TimerCommand) => {
    link.current?.send({ cmd: 'timer', ...c })
  }, [])

  const playGame = useCallback((c: GameCommand) => {
    link.current?.send({ cmd: 'game', ...c })
  }, [])

  useEffect(() => () => link.current?.disconnect(), [])

  const clearIncoming = useCallback(() => setIncoming(null), [])

  return {
    state, status, error, nets, scanning, log, sent, msgSent, msgKind, incoming, clearIncoming,
    connect, disconnect, scan, saveWifi, sendSignal, sendMessage, rename, setMatrix, setTimer, playGame,
    remembered: rememberedDevice(),
  }
}
