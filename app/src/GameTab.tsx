import { useEffect, useState } from 'react'
import type { BleStatus, GameCommand, GamesInfo } from './ble'
import { MatrixPreview } from './MatrixCard'
import { gameActive, gameOf, GAMES, ranking } from './games'

// Scheda "Gioca": sceglie e lancia un gioco sul display, fa da telecomando e mostra i record del gruppo.
export function GameTab({ games, status, onGame }: { games: GamesInfo; status: BleStatus; onGame: (c: GameCommand) => void }) {
  const active = gameActive(games)
  const [picked, setPicked] = useState(games.id)
  // partita iniziata da un altro telefono, o ripresa: mostro quella
  useEffect(() => {
    if (active) setPicked(games.id)
  }, [active, games.id])
  const id = active ? games.id : picked
  const game = gameOf(id)
  const over = games.state === 'over'
  const rank = ranking(games, id, status.name)

  return (
    <>
      <section className="preview-hero">
        <MatrixPreview cols={game.cols} bright={10} className="large" />
        <p className="hint center">{game.title}</p>
      </section>

      <div className="mode-grid" role="tablist" aria-label="Giochi">
        {GAMES.map((g) => (
          <button
            key={g.id}
            role="tab"
            aria-selected={g.id === id}
            className={'mode-tile' + (g.id === id ? ' active' : '')}
            disabled={active && g.id !== id}
            onClick={() => setPicked(g.id)}
          >
            <span className="mode-icon" aria-hidden="true">
              {g.icon}
            </span>
            {g.title}
          </button>
        ))}
      </div>

      <section className="card">
        {over && <p className="timer-time">{games.score}</p>}
        <p className="hint center">{over ? 'Partita finita.' : active ? 'Guarda il display e gioca da qui, oppure toccando il cuore.' : game.how}</p>
        {active ? (
          <>
            {/* al tocco, non al rilascio: contano i millisecondi */}
            <button
              className="jump"
              onPointerDown={() => onGame({ do: 'jump' })}
              onKeyDown={(e) => {
                if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) onGame({ do: 'jump' })
              }}
              onContextMenu={(e) => e.preventDefault()}
            >
              {over ? 'Rigioca' : games.state === 'ready' ? 'Parti' : game.action}
            </button>
            <button className="secondary" onClick={() => onGame({ do: 'stop' })}>
              Esci dal gioco
            </button>
          </>
        ) : (
          <button className="primary" onClick={() => onGame({ do: 'start', id })}>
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
