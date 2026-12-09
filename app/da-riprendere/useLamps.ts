import { useCallback, useEffect, useRef, useState } from 'react'
import mqtt, { type MqttClient } from 'mqtt'
import { parseMessage, topics, type LogItem, type SetPayload, type StatusPayload, type TouchPayload } from './protocol'
import type { Settings } from './settings'

export type Lamp = {
  id: string
  name: string
  online: boolean
  isLamp: boolean // false = un telefono (manda tocchi ma non pubblica "online")
  lastTouch: number // secondi epoch, 0 = mai
  status?: StatusPayload
  log: LogItem[]
}

export type Incoming = { id: string; name: string; at: number }
export type Conn = 'connecting' | 'online' | 'offline' | 'error'

// Collegamento via internet (MQTT su WebSocket) con tutte le lampade del gruppo.
export function useLamps(s: Settings) {
  const [conn, setConn] = useState<Conn>('connecting')
  const [error, setError] = useState('')
  const [lamps, setLamps] = useState<Record<string, Lamp>>({})
  const [incoming, setIncoming] = useState<Incoming | null>(null)
  const client = useRef<MqttClient | null>(null)

  useEffect(() => {
    const c = mqtt.connect(s.brokerUrl, {
      clientId: `app-${s.appId}-${Math.random().toString(16).slice(2, 6)}`,
      username: s.username || undefined,
      password: s.password || undefined,
      reconnectPeriod: 3000,
      connectTimeout: 8000,
      clean: true,
    })
    client.current = c

    const upsert = (id: string, patch: Partial<Lamp>) =>
      setLamps((prev) => {
        const old: Lamp = prev[id] ?? { id, name: id, online: false, isLamp: false, lastTouch: 0, log: [] }
        return { ...prev, [id]: { ...old, ...patch } }
      })

    c.on('connect', () => {
      setConn('online')
      setError('')
      c.subscribe(topics().subscribeAll, { qos: 1 })
    })
    c.on('reconnect', () => setConn('connecting'))
    c.on('offline', () => setConn('offline'))
    c.on('error', (e) => {
      setConn('error')
      setError(e.message)
    })

    c.on('message', (topic, buf, packet) => {
      const msg = parseMessage(topic, buf.toString())
      switch (msg.kind) {
        case 'online':
          upsert(msg.id, { online: msg.online, isLamp: true })
          break
        case 'info':
          if (msg.payload) upsert(msg.id, { name: msg.payload.name, isLamp: true })
          break
        case 'status':
          if (msg.payload) upsert(msg.id, { status: msg.payload })
          break
        case 'log':
          upsert(msg.id, { log: msg.items })
          break
        case 'touch': {
          if (!msg.payload) break
          const live = !packet.retain // retained = tocco vecchio, letto all'apertura dell'app
          const ts = live ? Math.floor(Date.now() / 1000) : msg.payload.ts
          upsert(msg.id, { name: msg.payload.name, lastTouch: ts })
          if (live && msg.id !== s.appId) {
            setIncoming({ id: msg.id, name: msg.payload.name, at: Date.now() })
            navigator.vibrate?.([80, 60, 80])
          }
        }
      }
    })

    return () => {
      c.end(true)
      client.current = null
    }
  }, [s.brokerUrl, s.username, s.password, s.appId])

  // Il telefono tocca come se fosse una lampada: retained, cosi' chi si accende dopo lo vede.
  const sendTouch = useCallback((): boolean => {
    const c = client.current
    if (!c?.connected) return false
    const payload: TouchPayload = { name: s.myName, ts: Math.floor(Date.now() / 1000) }
    c.publish(topics().touch(s.appId), JSON.stringify(payload), { qos: 1, retain: true })
    return true
  }, [s.appId, s.myName])

  const configureLamp = useCallback(
    (id: string, patch: SetPayload): boolean => {
      const c = client.current
      if (!c?.connected) return false
      c.publish(topics().set(id), JSON.stringify(patch), { qos: 1 })
      return true
    },
    [],
  )

  // Toglie dal broker i messaggi retained di una lampada che non esiste piu'.
  const forgetLamp = useCallback(
    (id: string) => {
      const c = client.current
      if (!c?.connected) return
      const t = topics()
      for (const topic of [t.online(id), t.info(id), t.status(id), t.log(id), t.touch(id)])
        c.publish(topic, '', { qos: 1, retain: true })
      setLamps((prev) => {
        const next = { ...prev }
        delete next[id]
        return next
      })
    },
    [],
  )

  const clearIncoming = useCallback(() => setIncoming(null), [])

  return { conn, error, lamps, incoming, clearIncoming, sendTouch, configureLamp, forgetLamp }
}
