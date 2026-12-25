// Protocollo MQTT v1, identico a quello del firmware (firmware/matrice/net.cpp).
//
// fl1/<g>/lamp/<id>/online  retained  "1" / "0"
// fl1/<g>/lamp/<id>/info    retained  {"name"}
// fl1/<g>/lamp/<id>/status  retained  {"ssid","rssi","ip"}
// fl1/<g>/lamp/<id>/log     retained  {"items":[{"d":"in"|"out","n","ts"}]}
// fl1/<g>/touch/<id>        retained  {"name","ts"}
// fl1/<g>/lamp/<id>/set               {"name"}
// fl1/<g>/msg/<id>                    {"name","text","ts"}  messaggio a tutte le matrici (non retained)
// fl1/<g>/game/<gioco>/<id> retained  {"name","best"}  record di ogni display (gioco = dino, tower, flappy, reflex)
// fl1/<g>/duel/<id>                   sfida ai riflessi tra due display (firmware/matrice/reflex.h)
//
// Il gruppo <g> e' fisso, come nel firmware (GROUP in config.h).

export const ROOT = 'fl1'
export const GROUP = 'gruppo_di_prova'

export type TouchPayload = { name: string; ts: number }
export type InfoPayload = { name: string; kind?: 'matrix' } // le lampade non hanno kind
export type StatusPayload = { ssid: string; rssi: number; ip: string }
export type LogItem = { d: 'in' | 'out'; n: string; ts: number; m?: string } // m = testo dei messaggi
export type MessagePayload = { name: string; text: string; ts: number }
export type SetPayload = { name: string }

export const topics = () => {
  const base = `${ROOT}/${GROUP}/`
  return {
    base,
    subscribeAll: `${base}#`,
    touch: (id: string) => `${base}touch/${id}`,
    info: (id: string) => `${base}lamp/${id}/info`,
    online: (id: string) => `${base}lamp/${id}/online`,
    status: (id: string) => `${base}lamp/${id}/status`,
    log: (id: string) => `${base}lamp/${id}/log`,
    set: (id: string) => `${base}lamp/${id}/set`,
    msg: (id: string) => `${base}msg/${id}`,
  }
}

export type Parsed =
  | { kind: 'touch'; id: string; payload: TouchPayload | null }
  | { kind: 'info'; id: string; payload: InfoPayload | null }
  | { kind: 'status'; id: string; payload: StatusPayload | null }
  | { kind: 'log'; id: string; items: LogItem[] }
  | { kind: 'online'; id: string; online: boolean }
  | { kind: 'other' }

function json<T>(text: string): T | null {
  if (!text) return null
  try {
    return JSON.parse(text) as T
  } catch {
    return null
  }
}

export function parseMessage(topic: string, text: string): Parsed {
  const base = `${ROOT}/${GROUP}/`
  if (!topic.startsWith(base)) return { kind: 'other' }
  const rest = topic.slice(base.length)
  let m = rest.match(/^touch\/([0-9a-f]{6})$/)
  if (m) return { kind: 'touch', id: m[1], payload: json<TouchPayload>(text) }
  m = rest.match(/^lamp\/([0-9a-f]{6})\/(info|status|log|online)$/)
  if (!m) return { kind: 'other' }
  const [, id, kind] = m
  if (kind === 'online') return { kind, id, online: text === '1' }
  if (kind === 'info') return { kind, id, payload: json<InfoPayload>(text) }
  if (kind === 'status') return { kind, id, payload: json<StatusPayload>(text) }
  return { kind: 'log', id, items: json<{ items: LogItem[] }>(text)?.items ?? [] }
}

// Il firmware accetta id di 6 caratteri esadecimali: anche il telefono ne usa uno.
export function randomId(): string {
  const b = crypto.getRandomValues(new Uint8Array(3))
  return Array.from(b, (x) => x.toString(16).padStart(2, '0')).join('')
}
