import type { LogItem } from './protocol'
import { timeAgo } from './time'

// Registro dei segnali: "↓ da Marco" (ricevuto) o "↑ inviato"; per i messaggi anche il testo.
export function LogList({ items, now, empty = 'Ancora nessun segnale' }: { items: LogItem[]; now: number; empty?: string }) {
  if (!items.length) return <p className="empty">{empty}</p>
  return (
    <ul className="log">
      {items.map((e, i) => (
        <li key={i} className={e.d}>
          <span className="arrow">{e.d === 'in' ? '↓' : '↑'}</span>
          <span className="log-text">
            {e.d === 'in' ? <>da <b>{e.n}</b></> : e.m ? 'messaggio inviato' : 'inviato'}
            {e.m && <span className="log-msg">“{e.m.replaceAll('<3', '♥')}”</span>}
          </span>
          <span className="log-time">{e.ts ? timeAgo(e.ts, now) : '—'}</span>
        </li>
      ))}
    </ul>
  )
}
