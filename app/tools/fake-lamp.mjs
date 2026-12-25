// Matrice finta da terminale: si comporta come il firmware (stesso protocollo MQTT).
// Serve per provare l'app senza hardware.
//
//   node tools/fake-lamp.mjs --name Marco
//   (Invio = tocco, scrivi un testo + Invio = messaggio alle matrici, "/cuori" = disegno di prova, "/record tower 42" = record a un gioco (dino, tower, flappy, reflex: 1000 - ms), Ctrl+C per spegnerla)
//   Accetta da sola le sfide ai riflessi, con tempi a caso tra 200 e 450 ms.
//
// Opzioni: --name --id a1b2c3 --broker wss://... --user --pass
import mqtt from 'mqtt'
import { randomBytes } from 'node:crypto'
import readline from 'node:readline'

const arg = (k, d) => {
  const i = process.argv.indexOf(`--${k}`)
  return i > 0 ? process.argv[i + 1] : d
}
const group = 'gruppo_di_prova' // fisso, come nel firmware
const id = arg('id', randomBytes(3).toString('hex'))
let name = arg('name', `Finta ${id}`)
let lastIn = { id: '', at: 0 } // ultimo tocco ricevuto
const log = [] // registro, piu' recente prima
const base = `fl1/${group}/`
const T = {
  online: `${base}lamp/${id}/online`,
  info: `${base}lamp/${id}/info`,
  touch: `${base}touch/${id}`,
  set: `${base}lamp/${id}/set`,
  status: `${base}lamp/${id}/status`,
  log: `${base}lamp/${id}/log`,
  msg: `${base}msg/${id}`,
  game: (g) => `${base}game/${g}/${id}`,
}

const c = mqtt.connect(arg('broker', 'wss://broker.hivemq.com:8884/mqtt'), {
  clientId: `lamp-${id}`,
  username: arg('user'),
  password: arg('pass'),
  will: { topic: T.online, payload: '0', retain: true, qos: 1 },
})

// disegno 32x8 -> righe di testo, per vedere nel terminale quelli che arrivano
const drawingToText = (hex) =>
  Array.from({ length: 8 }, (_, y) =>
    Array.from({ length: 32 }, (_, x) => ((parseInt(hex.slice(2 * x, 2 * x + 2), 16) >> y) & 1 ? '█' : '·')).join(''),
  ).join('\n')
// disegno di prova: quattro cuori
const HEART = ['.##.##.', '#######', '#######', '.#####.', '..###..', '...#...']
const heartsHex = () => {
  const cols = Array(32).fill(0)
  for (let k = 0; k < 4; k++)
    HEART.forEach((row, y) => [...row].forEach((ch, x) => ch === '#' && (cols[k * 8 + x] |= 1 << (y + 1))))
  return cols.map((c) => c.toString(16).padStart(2, '0')).join('')
}

const publishInfo = () => c.publish(T.info, JSON.stringify({ name, kind: 'matrix' }), { retain: true, qos: 1 })
const addLog = (d, n, m) => {
  log.unshift({ d, n, ts: Math.floor(Date.now() / 1000), ...(m ? { m } : {}) })
  log.length = Math.min(log.length, 10)
  c.publish(T.log, JSON.stringify({ items: log }), { retain: true, qos: 1 })
}

c.on('connect', () => {
  console.log(`✔ "${name}" (${id}) connessa, gruppo "${group}". Invio = tocco, testo + Invio = messaggio.`)
  c.publish(T.online, '1', { retain: true, qos: 1 })
  publishInfo()
  c.publish(T.status, JSON.stringify({ ssid: 'WiFi finto', rssi: -58, ip: '127.0.0.1' }), { retain: true, qos: 1 })
  c.publish(T.log, JSON.stringify({ items: log }), { retain: true, qos: 1 })
  c.subscribe([`${base}lamp/+/online`, `${base}lamp/+/info`, `${base}touch/+`, `${base}msg/+`, `${base}game/+/+`, `${base}duel/+`, T.set], { qos: 1 })
})
c.on('error', (e) => console.error('errore:', e.message))

c.on('message', (topic, buf, packet) => {
  const text = buf.toString()
  const rest = topic.slice(base.length)
  if (topic === T.set) {
    const p = JSON.parse(text)
    if (p.name) name = p.name
    console.log(`⚙︎  comando set ricevuto → nome "${name}"`)
    publishInfo()
    return
  }
  const m = rest.match(/^touch\/([0-9a-f]{6})$/)
  if (m && m[1] !== id && text) {
    const p = JSON.parse(text)
    if (packet.retain) console.log(`   (ultimo tocco salvato: ${p.name})`)
    else {
      console.log(p.both === id ? `✋ cinque, ${p.name}!` : `💡 ${p.name} ti pensa! (Invio entro 10 s = batti cinque)`)
      lastIn = p.both === id ? { id: '', at: 0 } : { id: m[1], at: Date.now() }
      addLog('in', p.name)
    }
    return
  }
  const mm = rest.match(/^msg\/([0-9a-f]{6})$/)
  if (mm && mm[1] !== id && text && !packet.retain) {
    const p = JSON.parse(text)
    if (p.draw) console.log(`🎨 disegno da ${p.name}:\n${drawingToText(p.draw)}`)
    else console.log(`✉️  messaggio da ${p.name}: "${p.text}"`)
    addLog('in', p.name, p.draw ? '(disegno)' : p.text)
    return
  }
  const d = rest.match(/^duel\/([0-9a-f]{6})$/)
  if (d && d[1] !== id && text) {
    const p = JSON.parse(text)
    const reply = (o) => c.publish(`${base}duel/${id}`, JSON.stringify({ ...o, to: d[1], name }))
    if (p.do === 'invite') {
      console.log(`⚡ ${p.name} mi sfida ai riflessi: accetto`)
      setTimeout(() => reply({ do: 'join' }), 1500)
    } else if (p.to === id && p.do === 'go') {
      const ms = 200 + Math.floor(Math.random() * 250)
      setTimeout(() => {
        console.log(`   round ${p.r}: io ${ms} ms`)
        reply({ do: 'time', r: p.r, ms })
      }, p.wait + ms)
    } else if (p.to === id && p.do === 'time') console.log(`   round ${p.r}: ${p.name} ${p.ms >= 3000 ? 'troppo presto' : p.ms >= 2000 ? 'non ha toccato' : p.ms + ' ms'}`)
    else if (p.to === id && p.do === 'bye') console.log(`   ${p.name} ha lasciato la sfida`)
    return
  }
  const g = rest.match(/^game\/([a-z]+)\/([0-9a-f]{6})$/)
  if (g && g[2] !== id && text) {
    const p = JSON.parse(text)
    console.log(`🎮 record di ${p.name} a ${g[1]}: ${p.best}${packet.retain ? ' (salvato)' : ''}`)
    return
  }
  const o = rest.match(/^lamp\/([0-9a-f]{6})\/online$/)
  if (o && o[1] !== id) console.log(`   matrice ${o[1]} ${text === '1' ? 'online' : 'offline'}`)
})

readline.createInterface({ input: process.stdin }).on('line', (line) => {
  const text = line.trim()
  if (text === '/cuori') {
    c.publish(T.msg, JSON.stringify({ name, draw: heartsHex(), ts: Math.floor(Date.now() / 1000) }), { qos: 1 })
    addLog('out', name, '(disegno)')
    console.log('🎨 disegno inviato (quattro cuori)')
    return
  }
  const r = text.match(/^\/record (dino|tower|flappy|reflex) (\d+)$/)
  if (r) {
    c.publish(T.game(r[1]), JSON.stringify({ name, best: +r[2] }), { retain: true, qos: 1 })
    console.log(`🎮 record pubblicato a ${r[1]}: ${r[2]}`)
    return
  }
  if (text) {
    c.publish(T.msg, JSON.stringify({ name, text, ts: Math.floor(Date.now() / 1000) }), { qos: 1 })
    addLog('out', name, text)
    console.log(`✉️  messaggio inviato: "${text}"`)
    return
  }
  const both = Date.now() - lastIn.at < 10000 ? lastIn.id : undefined // batti cinque, vedi firmware/matrice/together.h
  if (both) console.log('✋ batti cinque!')
  lastIn = { id: '', at: 0 }
  c.publish(T.touch, JSON.stringify({ name, ts: Math.floor(Date.now() / 1000), both }), { retain: true, qos: 1 })
  addLog('out', name)
  console.log('♥  tocco inviato')
})

process.on('SIGINT', () => {
  c.publish(T.online, '0', { retain: true, qos: 1 }, () => c.end(false, () => process.exit(0)))
})
