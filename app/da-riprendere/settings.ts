import { randomId } from './protocol'

// Impostazioni salvate sul telefono (localStorage). Non stanno nel codice:
// la password del broker la conosce solo chi riceve il link di configurazione.
export type Settings = {
  brokerUrl: string // es. wss://xxxx.s1.eu.hivemq.cloud:8884/mqtt
  username: string
  password: string
  myName: string // come mi vedono le lampade quando tocco dal telefono
  appId: string // id "da lampada" di questo telefono
}

const KEY = 'friendship-lamp/settings'

export const DEFAULTS: Omit<Settings, 'appId'> = {
  brokerUrl: 'wss://broker.hivemq.com:8884/mqtt',
  username: '',
  password: '',
  myName: '',
}

export function loadSettings(): Settings | null {
  try {
    const raw = localStorage.getItem(KEY)
    if (!raw) return null
    const s = { ...DEFAULTS, ...JSON.parse(raw) } as Settings
    if (!s.appId) s.appId = randomId()
    return s.myName ? s : null
  } catch {
    return null
  }
}

export function saveSettings(s: Settings) {
  localStorage.setItem(KEY, JSON.stringify(s))
}

// ---------- link di configurazione ----------
// I dati del broker viaggiano nel frammento "#" dell'URL,
// che il browser non manda mai al server che ospita l'app.

type Shared = Pick<Settings, 'brokerUrl' | 'username' | 'password'>

const b64 = {
  enc: (s: string) => btoa(unescape(encodeURIComponent(s))).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, ''),
  dec: (s: string) => decodeURIComponent(escape(atob(s.replace(/-/g, '+').replace(/_/g, '/')))),
}

export function makeSetupLink(s: Settings): string {
  const shared: Shared = { brokerUrl: s.brokerUrl, username: s.username, password: s.password }
  const url = new URL(location.href)
  url.hash = `setup=${b64.enc(JSON.stringify(shared))}`
  return url.toString()
}

export function readSetupLink(): Partial<Shared> | null {
  const m = location.hash.match(/setup=([\w-]+)/)
  if (!m) return null
  try {
    return JSON.parse(b64.dec(m[1])) as Partial<Shared>
  } catch {
    return null
  }
}

export function clearSetupLink() {
  history.replaceState(null, '', location.pathname + location.search)
}
