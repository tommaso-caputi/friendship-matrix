import type { BleStatus, GameAction, GameInfo } from './ble'
import { MatrixPreview } from './MatrixCard'
import { DINO_COLS, gameActive, ranking } from './dino'

// Scheda "Gioca": lancia il dinosauro sul display e mostra i record del gruppo.
export function GameTab({ game, status, onGame }: { game: GameInfo; status: BleStatus; onGame: (a: GameAction) => void }) {
  const active = gameActive(game)
  const rank = ranking(game, status.name)
  return (
    <>
      <section className="preview-hero">
        <MatrixPreview cols={DINO_COLS} bright={10} className="large" />
        <p className="hint center">Dinosauro</p>
      </section>

      <section className="card">
        {game.state === 'over' && <p className="timer-time">{game.score}</p>}
        <p className="hint center">
          {game.state === 'over'
            ? 'Partita finita.'
            : active
              ? 'Guarda il display e salta da qui, oppure toccando il cuore.'
              : 'Salta gli ostacoli dall’app o toccando il cuore sul display. Un punto per ogni ostacolo, sempre più veloce.'}
        </p>
        {active ? (
          <>
            {/* al tocco, non al rilascio: nel salto contano i millisecondi */}
            <button
              className="jump"
              onPointerDown={() => onGame('jump')}
              onKeyDown={(e) => {
                if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) onGame('jump')
              }}
              onContextMenu={(e) => e.preventDefault()}
            >
              {game.state === 'over' ? 'Rigioca' : 'Salta'}
            </button>
            <button className="secondary" onClick={() => onGame('stop')}>
              Esci dal gioco
            </button>
          </>
        ) : (
          <button className="primary" onClick={() => onGame('start')}>
            Gioca sul display
          </button>
        )}
      </section>

      <section className="card">
        <h2>Record</h2>
        {rank.length === 0 && <p className="hint">Nessuno ha ancora giocato: il primo record è tuo.</p>}
        {rank.length > 0 && (
          <ol className="ranking">
            {rank.map((r, i) => (
              <li key={r.name + i} className={r.me ? 'me' : ''}>
                <span>
                  {i === 0 ? '🏆 ' : ''}
                  {r.name}
                </span>
                <b>{r.best}</b>
              </li>
            ))}
          </ol>
        )}
        {!status.mqtt && <p className="hint warn">Il display non è connesso a internet: i record degli altri arrivano dopo.</p>}
      </section>
    </>
  )
}
