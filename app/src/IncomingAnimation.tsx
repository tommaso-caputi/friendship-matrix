import { useEffect, type CSSProperties } from 'react'
import { MatrixPreview } from './MatrixCard'
import { hexToCols } from './matrixText'

export const INCOMING_MS = 5000

const HEART = 'M12 21s-7.5-4.6-10-9.3C.3 8.4 2.2 4 6.2 4c2.2 0 3.9 1.2 5.8 3.3C13.9 5.2 15.6 4 17.8 4c4 0 5.9 4.4 4.2 7.7C19.5 16.4 12 21 12 21z'

// cuoricini che salgono: posizione orizzontale (%), ritardo (s), dimensione (px), durata (s)
const FLOATERS = [
  [8, 0.2, 18, 2.4], [22, 0.9, 12, 2.0], [35, 0.5, 22, 2.8], [50, 1.3, 14, 2.2], [64, 0.1, 16, 2.5],
  [78, 0.7, 24, 2.9], [90, 1.1, 12, 2.1], [15, 1.6, 20, 2.6], [70, 1.8, 14, 2.3], [44, 2.0, 10, 2.0],
] as const

function Heart({ className, style }: { className?: string; style?: CSSProperties }) {
  return (
    <svg className={className} style={style} viewBox="0 0 24 24" aria-hidden="true">
      <path d={HEART} fill="currentColor" />
    </svg>
  )
}

// Animazione a schermo intero quando la matrice riceve un segnale:
// il cuore nasce, batte con onde e cuoricini, poi sale e arriva il nome.
// Con un messaggio (text) al posto di "ti pensa" compare il testo, e resta un po' di piu' per leggerlo.
// Con un disegno (draw) compare il disegno sotto il nome.
// together = batti cinque: vi siete toccati quasi insieme.
type Props = { name: string; text?: string; draw?: string; together?: boolean; onDone: () => void }
export function IncomingAnimation({ name, text, draw, together, onDone }: Props) {
  const caption = together ? 'batti cinque!' : 'ti pensa'
  const extra = !!(text || draw)
  useEffect(() => {
    const t = setTimeout(onDone, extra ? INCOMING_MS + 6000 : INCOMING_MS)
    return () => clearTimeout(t)
  }, [onDone, extra])

  return (
    <div className="incoming-anim" onClick={onDone} role="status" aria-label={text ? `${name}: ${text}` : `${name} ${caption}`}>
      <div className="floaters">
        {FLOATERS.map(([x, d, s, dur], i) => (
          <Heart
            key={i}
            className="floater"
            style={{ left: `${x}%`, width: s, height: s, animationDelay: `${d}s`, animationDuration: `${dur}s` }}
          />
        ))}
      </div>

      <div className="big-heart-move">
        <div className="ripples">
          <span />
          <span />
        </div>
        <div className="big-heart-pop">
          <Heart className="big-heart-beat" />
        </div>
      </div>

      <div className="incoming-text">
        <p className="incoming-who">{name}</p>
        {draw ? (
          <div className="incoming-msg incoming-draw">
            <MatrixPreview cols={hexToCols(draw)} bright={15} />
          </div>
        ) : (
          <p className={text ? 'incoming-msg incoming-text-msg' : 'incoming-msg'}>{text ? `“${text.replaceAll('<3', '♥')}”` : caption}</p>
        )}
      </div>
    </div>
  )
}
