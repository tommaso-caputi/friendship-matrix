import { useEffect, useMemo, useState } from 'react'
import type { BleStatus } from './ble'
import { MatrixPreview } from './MatrixCard'
import { clampBytes, columns } from './matrixText'

const COLS = 32
const PREVIEW_MS = 40 // velocita' media della matrice

type Props = {
  status: BleStatus
  sent: '' | 'sending' | 'ok' | 'fail'
  onSend: (m: { text: string }) => void
}

// Messaggio a tutte le altre matrici del gruppo: sulla loro matrice parte l'animazione del segnale,
// poi scorre "Nome: testo" 3 volte e tornano a quello che mostravano. Le lampade non lo vedono.
export function MessageCard({ status, sent, onSend }: Props) {
  const [text, setText] = useState('')
  const [frame, setFrame] = useState(0)
  const matrices = status.matrices // undefined con i firmware vecchi

  // dopo l'invio riuscito svuoto il campo
  useEffect(() => {
    if (sent === 'ok') setText('')
  }, [sent])

  // anteprima: come lo vedranno le altre (scorre "Nome: testo")
  const cols = useMemo(() => columns(text.trim() ? `${status.name}: ${text}` : ''), [text, status.name])
  useEffect(() => {
    if (!cols.length) return
    setFrame(0)
    const t = window.setInterval(() => setFrame((f) => f + 1), PREVIEW_MS)
    return () => window.clearInterval(t)
  }, [cols])
  const padded = [...Array(COLS).fill(0), ...cols, ...Array(COLS).fill(0)]
  const k = cols.length ? frame % (cols.length + COLS) : 0
  const shown = padded.slice(k, k + COLS)

  const nobody = matrices === 0
  const canSend = status.mqtt && !nobody && text.trim().length > 0 && sent !== 'sending'

  return (
    <section className="card">
      <h2>Scrivi alle altre matrici</h2>
      <MatrixPreview cols={shown} bright={8} />
      <form
        className="name-row"
        onSubmit={(e) => {
          e.preventDefault()
          if (canSend) onSend({ text: text.trim() })
        }}
      >
        <input
          value={text}
          placeholder="Buon Natale <3"
          aria-label="Messaggio per le altre matrici"
          onChange={(e) => setText(clampBytes(e.target.value))}
        />
        <button type="submit" className="primary" disabled={!canSend}>
          {sent === 'sending' ? 'Invio…' : 'Invia'}
        </button>
      </form>
      <p className={'hint' + (sent === 'fail' ? ' warn' : '')}>{hint(status, sent, matrices)}</p>
    </section>
  )
}

function hint(st: BleStatus, sent: Props['sent'], matrices?: number) {
  if (sent === 'ok') return 'Messaggio inviato!'
  if (sent === 'fail') return 'Messaggio non inviato: la matrice non è connessa a internet.'
  if (!st.mqtt) return 'Serve la connessione a internet.'
  if (matrices === 0) return 'Nessun’altra matrice online: il messaggio arriva solo a chi è acceso in quel momento.'
  const who = matrices === undefined ? 'Lo ricevono tutte le matrici online' : `Lo ricevono ${matrices === 1 ? '1 matrice' : `${matrices} matrici`} online`
  return `${who}: scorre 3 volte, poi tornano all'orologio. Puoi usare <3 per un cuore.`
}
