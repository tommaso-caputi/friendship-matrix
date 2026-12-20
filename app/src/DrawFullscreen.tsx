import { useEffect, useLayoutEffect, useRef, useState } from 'react'
import { DrawEditor } from './DrawEditor'

type Props = {
  cols: number[]
  onChange: (cols: number[]) => void
  onClose: () => void
  onSend: () => void
  canSend: boolean
  sendLabel: string
}

// Il telefono e' in verticale? Allora ruoto l'editor di 90 gradi: lo si usa girando il telefono,
// anche con il blocco della rotazione attivo (una pagina web non puo' forzare l'orizzontale).
function usePortrait() {
  const query = '(orientation: portrait)'
  const [portrait, setPortrait] = useState(() => window.matchMedia(query).matches)
  useEffect(() => {
    const mq = window.matchMedia(query)
    const on = () => setPortrait(mq.matches)
    mq.addEventListener('change', on)
    return () => mq.removeEventListener('change', on)
  }, [])
  return portrait
}

const UNDO_MAX = 50

// Editor del disegno a tutto schermo, in orizzontale: i LED sono grandi il doppio rispetto alla scheda.
export function DrawFullscreen({ cols, onChange, onClose, onSend, canSend, sendLabel }: Props) {
  const portrait = usePortrait()
  const [erase, setErase] = useState(false)
  const history = useRef<number[][]>([])
  const [undoCount, setUndoCount] = useState(0)
  const latest = useRef(cols)
  useLayoutEffect(() => {
    latest.current = cols
  }, [cols])

  // niente scorrimento della pagina sotto l'editor
  useEffect(() => {
    const prev = document.body.style.overflow
    document.body.style.overflow = 'hidden'
    return () => {
      document.body.style.overflow = prev
    }
  }, [])

  const remember = () => {
    history.current = [...history.current.slice(-(UNDO_MAX - 1)), latest.current]
    setUndoCount(history.current.length)
  }
  const apply = (next: number[]) => {
    remember()
    onChange(next)
  }
  const undo = () => {
    const prev = history.current.pop()
    setUndoCount(history.current.length)
    if (prev) onChange(prev)
  }
  const empty = cols.every((c) => c === 0)

  return (
    <div className="draw-full" role="dialog" aria-label="Disegno a schermo intero">
      <div className={'draw-stage' + (portrait ? ' rotated' : '')}>
        <div className="draw-toolbar">
          <div className="seg" role="tablist" aria-label="Strumento">
            <button role="tab" aria-selected={!erase} className={!erase ? 'active' : ''} onClick={() => setErase(false)}>
              ✏️ Matita
            </button>
            <button role="tab" aria-selected={erase} className={erase ? 'active' : ''} onClick={() => setErase(true)}>
              🧽 Gomma
            </button>
          </div>
          <button className="tool" disabled={!undoCount} onClick={undo}>
            ↶ Annulla
          </button>
          <button className="tool" onClick={() => apply(cols.map((c) => ~c & 0xff))}>
            Inverti
          </button>
          <button className="tool" disabled={empty} onClick={() => apply(Array(32).fill(0))}>
            Cancella
          </button>
          <span className="grow" />
          <button className="tool" disabled={!canSend || empty} onClick={onSend}>
            {sendLabel}
          </button>
          <button className="tool done" onClick={onClose}>
            Fatto
          </button>
        </div>
        <div className="draw-canvas">
          <DrawEditor cols={cols} erase={erase} onChange={onChange} onStrokeStart={remember} rotated={portrait} className="big" />
        </div>
      </div>
    </div>
  )
}
