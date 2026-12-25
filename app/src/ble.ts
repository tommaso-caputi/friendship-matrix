// Collegamento Bluetooth con una matrice (Web Bluetooth: Bluefy su iPhone, Chrome su Mac/Android).
// Protocollo: righe JSON, descritto in firmware/matrice/ble.h.

export type LogItem = { d: 'in' | 'out'; n: string; ts: number; m?: string } // m = testo dei messaggi

export const SERVICE = 'c21f0001-1178-41ee-8f59-90e32e113b7e'
const RX = 'c21f0002-1178-41ee-8f59-90e32e113b7e' // app -> matrice
const TX = 'c21f0003-1178-41ee-8f59-90e32e113b7e' // matrice -> app

export type WifiState = 'none' | 'connecting' | 'ok' | 'fail'

// Matrice LED: orologio, meteo, testo scelto (fisso se ci sta, altrimenti scorre), disegno o spenta.
// draw = 32 colonne in 64 cifre esadecimali (bit 0 = riga in alto); assente nei firmware vecchi.
export type MatrixMode = 'clock' | 'weather' | 'text' | 'draw' | 'off'

// Meteo della citta' scelta: t = gradi, c = codice WMO, day = giorno/notte, ts = quando e' stato letto.
// t, c, day, ts mancano finche' la matrice non ha un dato (es. non ancora online).
export type WeatherInfo = { place: string; lat: number; lon: number; t?: number; c?: number; day?: boolean; ts?: number }
export type WeatherPlace = { place: string; lat: number; lon: number }

// Timer/pomodoro, sopra la modalita' scelta. total e left in ms; "at" lo aggiunge l'app: quando e' arrivato left.
export type TimerInfo = {
  state: 'idle' | 'run' | 'pause' | 'done' // done = tempo scaduto, avviso in corso
  kind?: 'timer' | 'pomo'
  rest?: boolean // pomodoro: pausa
  round?: number
  rounds?: number
  total?: number
  left?: number
  shown?: boolean // false = va avanti ma il display mostra altro
  at?: number
}
export type TimerCommand =
  | { do: 'pause' | 'resume' | 'stop' | 'show' }
  | { do: 'start'; kind: 'timer'; min: number }
  | { do: 'start'; kind: 'pomo'; work: number; rest: number; rounds: number }

// Modalita' notte: from/to in minuti da mezzanotte, off = LED spenti invece che al minimo.
export type NightSettings = { on: boolean; from: number; to: number; off: boolean }
// now = siamo nella fascia, blank = adesso i LED sono spenti (lo dice il display)
export type NightInfo = NightSettings & { now: boolean; blank: boolean }

// Giochi: best = record di questo display, others = quelli degli altri. Durante la corsa lo stato non arriva, solo "run" alla partenza.
export type GameId = 'dino' | 'tower' | 'flappy' | 'reflex'
export type GamesInfo = {
  id: GameId // il gioco attuale, o l'ultimo
  state: 'idle' | 'ready' | 'run' | 'over'
  score: number
  note?: string // riflessi: chi sfida, o com'è finita
  best: Partial<Record<GameId, number>>
  others: ({ n: string } & Partial<Record<GameId, number>>)[]
}
export type GameCommand = { do: 'start'; id: GameId } | { do: 'stop' | 'jump' } // jump = come toccare il cuore: parte, gioca, rigioca

export type MatrixSettings = {
  mode: MatrixMode
  text: string
  bright: number
  speed: number
  draw?: string
  alt?: boolean // Meteo: alterna con l'orologio (assente nei firmware senza meteo)
  wx?: WeatherInfo | Record<string, never> // vuoto = nessuna citta' scelta
  timer?: TimerInfo // assente nei firmware senza timer
  night?: NightInfo // assente nei firmware senza modalita' notte
  games?: GamesInfo // assente nei firmware vecchi
}

export type BleStatus = {
  id: string
  name: string
  wifi: WifiState
  ssid: string
  rssi?: number
  ip?: string
  reason: number
  mqtt: boolean
  peers: number
  matrices?: number // altre matrici online, quelle che ricevono i messaggi (assente nei firmware vecchi)
  online?: string[] // nomi di chi e' online (assente nei firmware vecchi)
  clock: boolean
  mx?: MatrixSettings // assente nei firmware vecchi, senza matrice
}
// Modifica alle impostazioni della matrice: solo i campi cambiati; per il meteo si manda solo la citta'.
export type MatrixPatch = Partial<Omit<MatrixSettings, 'wx' | 'timer' | 'night' | 'games'>> & { wx?: WeatherPlace; night?: Partial<NightSettings> }
export type Network = { s: string; r: number; l: boolean }

export type BleEvent =
  | ({ t: 'status' } & BleStatus)
  | { t: 'scan'; nets: Network[] }
  | { t: 'log'; items: LogItem[] }
  | { t: 'sent'; ok: boolean }
  | { t: 'msgsent'; ok: boolean } // risposta all'invio di un messaggio
  | { t: 'saved' }
  | { t: 'run' } // la partita e' iniziata
  | { t: 'incoming'; n: string; m?: string; d?: string; b?: boolean } // segnale ricevuto (m = testo di un messaggio, d = disegno, b = batti cinque)

export type BleCommand =
  | { cmd: 'status' | 'scan' | 'touch' | 'log' }
  | { cmd: 'wifi'; ssid: string; pass: string }
  | { cmd: 'config'; name: string }
  | { cmd: 'msg'; text?: string; draw?: string } // testo o disegno a tutte le altre matrici
  | ({ cmd: 'matrix' } & MatrixPatch)
  | ({ cmd: 'timer' } & TimerCommand)
  | ({ cmd: 'game' } & GameCommand)

export const bleSupported = () => typeof navigator !== 'undefined' && !!navigator.bluetooth

// ---------- ultima matrice usata, per il collegamento automatico ----------

const LAST_KEY = 'friendship-matrix/last-device'
export type Remembered = { id: string; name: string }

export function rememberDevice(d: BluetoothDevice) {
  localStorage.setItem(LAST_KEY, JSON.stringify({ id: d.id, name: d.name ?? 'Display' }))
}
export function rememberedDevice(): Remembered | null {
  try {
    return JSON.parse(localStorage.getItem(LAST_KEY) ?? 'null')
  } catch {
    return null
  }
}

// Ritrova la matrice gia' autorizzata. Serve navigator.bluetooth.getDevices():
// non tutti i browser ce l'hanno (in Chrome per Mac puo' servire un flag, vedi README).
export async function findRemembered(): Promise<BluetoothDevice | null> {
  const last = rememberedDevice()
  if (!last || !navigator.bluetooth?.getDevices) return null
  const devices = await navigator.bluetooth.getDevices()
  return devices.find((d) => d.id === last.id) ?? null
}

// Aspetta che la matrice si faccia sentire (pubblicita' BLE): cosi' sappiamo che e' accesa e vicina.
// Se il browser non sa "ascoltare", si prova direttamente a collegarsi.
export async function waitUntilNearby(device: BluetoothDevice, ms: number): Promise<boolean> {
  if (!device.watchAdvertisements) return true
  const ctrl = new AbortController()
  try {
    return await new Promise<boolean>((resolve) => {
      const timer = setTimeout(() => resolve(false), ms)
      device.addEventListener('advertisementreceived', () => {
        clearTimeout(timer)
        resolve(true)
      }, { once: true })
      device.watchAdvertisements({ signal: ctrl.signal }).catch(() => {
        clearTimeout(timer)
        resolve(true) // ascolto non disponibile: tento comunque
      })
    })
  } finally {
    ctrl.abort()
  }
}

export function withTimeout<T>(p: Promise<T>, ms: number): Promise<T> {
  return Promise.race([p, new Promise<T>((_, reject) => setTimeout(() => reject(new Error('timeout')), ms))])
}

export class LampLink {
  private rx?: BluetoothRemoteGATTCharacteristic
  private buffer = ''
  private queue: Promise<void> = Promise.resolve()
  readonly device: BluetoothDevice
  private tx?: BluetoothRemoteGATTCharacteristic
  onEvent: (e: BleEvent) => void = () => {}
  onDisconnect: () => void = () => {}

  private constructor(device: BluetoothDevice) {
    this.device = device
    device.addEventListener('gattserverdisconnected', () => this.onDisconnect())
  }

  // Apre la finestra di scelta del dispositivo: mostra solo le matrici.
  static async pick(): Promise<LampLink> {
    const device = await navigator.bluetooth.requestDevice({ filters: [{ services: [SERVICE] }] })
    return new LampLink(device)
  }

  // Matrice gia' autorizzata in passato (da getDevices), senza riaprire la finestra di scelta.
  static from(device: BluetoothDevice): LampLink {
    return new LampLink(device)
  }

  // Collega (o ricollega, senza riaprire la finestra) lo stesso dispositivo.
  async connect() {
    this.buffer = ''
    const gatt = await this.device.gatt!.connect()
    const svc = await gatt.getPrimaryService(SERVICE)
    this.rx = await svc.getCharacteristic(RX)
    const tx = await svc.getCharacteristic(TX)
    // dopo un ricollegamento il browser puo' ridare lo stesso oggetto: il listener va messo una volta sola
    this.tx?.removeEventListener('characteristicvaluechanged', this.onValue)
    tx.removeEventListener('characteristicvaluechanged', this.onValue)
    tx.addEventListener('characteristicvaluechanged', this.onValue)
    this.tx = tx
    await tx.startNotifications()
    await this.send({ cmd: 'status' })
    await this.send({ cmd: 'log' })
  }

  get connected() {
    return !!this.device.gatt?.connected
  }

  disconnect() {
    this.device.gatt?.disconnect()
  }

  private onValue = (ev: Event) => {
    const v = (ev.target as BluetoothRemoteGATTCharacteristic).value!
    this.receive(new TextDecoder().decode(v))
  }

  // le notifiche arrivano a pezzi: ricompongo fino al '\n'
  private receive(chunk: string) {
    this.buffer += chunk
    let i
    while ((i = this.buffer.indexOf('\n')) >= 0) {
      const line = this.buffer.slice(0, i)
      this.buffer = this.buffer.slice(i + 1)
      try {
        this.onEvent(JSON.parse(line) as BleEvent)
      } catch {
        /* riga rovinata: la salto */
      }
    }
  }

  // una scrittura alla volta: il Bluetooth non ne accetta due insieme
  send(cmd: BleCommand): Promise<void> {
    const data = new TextEncoder().encode(JSON.stringify(cmd))
    // la mossa in un gioco deve arrivare subito: se il display lo permette non aspetto la conferma
    const fast = cmd.cmd === 'game' && cmd.do === 'jump' && this.rx?.properties.writeWithoutResponse
    this.queue = this.queue
      .then(() => (fast ? this.rx?.writeValueWithoutResponse(data) : this.rx?.writeValueWithResponse(data)))
      .catch(() => {})
    return this.queue
  }
}

// Motivi di disconnessione WiFi dell'ESP32 (esp_wifi_types.h) in parole.
export function wifiReason(code: number): string {
  if (code === 201) return 'rete non trovata'
  if (code === 202 || code === 15 || code === 204 || code === 2) return 'password errata'
  return code ? `errore ${code}` : ''
}
