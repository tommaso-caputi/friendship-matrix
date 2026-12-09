export function timeAgo(ts: number, now = Date.now() / 1000): string {
  if (!ts) return 'mai'
  const s = Math.max(0, now - ts)
  if (s < 60) return 'adesso'
  if (s < 3600) return `${Math.floor(s / 60)} min fa`
  const h = Math.floor(s / 3600)
  if (s < 86400) return `${h} ${h === 1 ? 'ora' : 'ore'} fa`
  const d = Math.floor(s / 86400)
  return `${d} ${d === 1 ? 'giorno' : 'giorni'} fa`
}

// Qualita' del WiFi a partire dall'RSSI (dBm).
export function signal(rssi?: number) {
  if (rssi == null) return ''
  if (rssi > -55) return 'segnale ottimo'
  if (rssi > -67) return 'segnale buono'
  if (rssi > -77) return 'segnale debole'
  return 'segnale pessimo'
}
