import { useEffect, useRef, useState } from 'react'
import type { BleStatus, MatrixPatch, MatrixSettings } from './ble'
import { colsToHex, hexToCols } from './matrixText'
import { MatrixPreview, sendHint, useDebouncedChange, type SendState } from './MatrixCard'
import { DrawFullscreen } from './DrawFullscreen'

type Props = {
  mx: MatrixSettings
  onChange: (patch: MatrixPatch) => void
  status: BleStatus
  sent: SendState
  sentKind: 'text' | 'draw'
  onSend: (m: { draw: string }) => void
}

// Scheda "Disegna": il disegno si fa a schermo intero, in orizzontale; la matrice si aggiorna mentre disegni.
export function DrawTab({ mx, onChange, status, sent, sentKind, onSend }: Props) {
  const [cols, setCols] = useState(() => hexToCols(mx.draw))
  const [open, setOpen] = useState(false)
  const drawing = useRef(false) // mentre disegni non mi riallineo a quello che rimanda la matrice
  const drawTimer = useRef<number | undefined>(undefined)
  const later = useDebouncedChange(onChange)

  useEffect(() => {
    if (!drawing.current) setCols(hexToCols(mx.draw))
  }, [mx.draw])
  useEffect(() => () => window.clearTimeout(drawTimer.current), [])

  const change = (next: number[]) => {
    setCols(next)
    drawing.current = true
    later({ mode: 'draw', draw: colsToHex(next) })
    window.clearTimeout(drawTimer.current)
    drawTimer.current = window.setTimeout(() => (drawing.current = false), 1500)
  }

  const empty = cols.every((c) => c === 0)
  const canSend = status.mqtt && status.matrices !== 0 && sent !== 'sending'
  const drawSent = sentKind === 'draw' ? sent : ''
  const send = () => onSend({ draw: colsToHex(cols) })
  const sendLabel = drawSent === 'sending' ? 'Invio…' : drawSent === 'ok' ? 'Inviato ♥' : 'Invia'

  return (
    <>
      <section className="preview-hero">
        <button className="preview-button" onClick={() => setOpen(true)} aria-label="Disegna a schermo intero">
          <MatrixPreview cols={cols} bright={15} className="large" />
        </button>
        <p className="hint center">{empty ? 'Ancora vuoto: tocca per disegnare' : 'Tocca il disegno per modificarlo'}</p>
      </section>

      <button className="primary" onClick={() => setOpen(true)}>
        Disegna a schermo intero
      </button>
      {mx.mode !== 'draw' && !empty && (
        <button className="secondary" onClick={() => onChange({ mode: 'draw', draw: colsToHex(cols) })}>
          Mostralo sul mio display
        </button>
      )}

      <section className="card">
        <h2>Manda agli amici</h2>
        <button className="primary" disabled={!canSend || empty} onClick={send}>
          {drawSent === 'sending' ? 'Invio…' : 'Invia agli altri display'}
        </button>
        <p className={'hint' + (drawSent === 'fail' ? ' warn' : '')}>{sendHint(status, drawSent, 'draw')}</p>
      </section>

      {open && (
        <DrawFullscreen
          cols={cols}
          onChange={change}
          onClose={() => setOpen(false)}
          onSend={send}
          canSend={canSend}
          sendLabel={sendLabel}
        />
      )}
    </>
  )
}
