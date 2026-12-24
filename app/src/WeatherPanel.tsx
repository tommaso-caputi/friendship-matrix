import { useEffect, useState } from 'react'
import type { MatrixPatch, MatrixSettings, WeatherPlace } from './ble'
import { currentPlace, hasData, searchPlaces, weatherLabel, type PlaceResult } from './weather'
import { timeAgo } from './time'
import { WeatherValues } from './WeatherValues'

type Props = {
  mx: MatrixSettings
  onChange: (patch: MatrixPatch) => void
}

// Modalita' Meteo: citta' (ricerca o posizione del telefono), dato attuale, alternanza con l'orologio.
// Il meteo mostrato dalla matrice lo scarica lei ogni 15 minuti (serve che sia online);
// i valori dettagliati li scarica il telefono (WeatherValues).
export function WeatherPanel({ mx, onChange }: Props) {
  const wx = mx.wx && 'place' in mx.wx ? mx.wx : null
  const [searching, setSearching] = useState(!wx)
  const [query, setQuery] = useState('')
  const [results, setResults] = useState<PlaceResult[] | null>(null)
  const [busy, setBusy] = useState(false)
  const [error, setError] = useState('')

  // cerco mentre scrivi, con una piccola pausa
  useEffect(() => {
    const q = query.trim()
    if (q.length < 2) {
      setResults(null)
      return
    }
    const ctrl = new AbortController()
    const t = window.setTimeout(() => {
      setError('')
      searchPlaces(q, ctrl.signal)
        .then(setResults)
        .catch((e) => {
          if ((e as Error).name !== 'AbortError') setError('Ricerca non riuscita: il telefono è connesso a internet?')
        })
    }, 300)
    return () => {
      window.clearTimeout(t)
      ctrl.abort()
    }
  }, [query])

  const choose = (p: WeatherPlace) => {
    onChange({ mode: 'weather', wx: { place: p.place.slice(0, 20), lat: p.lat, lon: p.lon } })
    setSearching(false)
    setQuery('')
    setResults(null)
  }

  const useHere = async () => {
    setBusy(true)
    setError('')
    try {
      choose(await currentPlace())
    } catch (e) {
      setError((e as Error).message)
    } finally {
      setBusy(false)
    }
  }

  return (
    <section className="card">
      {wx && !searching && (
        <div className="row">
          <div>
            <h2>{wx.place}</h2>
            <p className="hint">
              {hasData(wx)
                ? `Sul display: ${wx.t}° · ${weatherLabel(wx.c, wx.day !== false)}${wx.ts ? ` · aggiornato ${timeAgo(wx.ts, Date.now() / 1000)}` : ''}`
                : 'In attesa del meteo: il display lo scarica appena è online.'}
            </p>
          </div>
          <button className="ghost" onClick={() => setSearching(true)}>
            Cambia
          </button>
        </div>
      )}

      {wx && !searching && <WeatherValues key={`${wx.lat},${wx.lon}`} lat={wx.lat} lon={wx.lon} />}

      {searching && (
        <>
          <h2>Di quale città?</h2>
          <input
            value={query}
            placeholder="Cerca una città…"
            aria-label="Cerca una città"
            autoFocus={!!wx}
            onChange={(e) => setQuery(e.target.value)}
          />
          {results && results.length === 0 && <p className="hint">Nessuna città trovata.</p>}
          {results && results.length > 0 && (
            <ul className="nets">
              {results.map((r) => (
                <li key={`${r.lat},${r.lon}`}>
                  <button onClick={() => choose(r)}>
                    <span>{r.place}</span>
                    <span className="hint">{r.detail}</span>
                  </button>
                </li>
              ))}
            </ul>
          )}
          <div className="button-row">
            <button className="secondary" disabled={busy} onClick={useHere}>
              {busy ? 'Cerco la posizione…' : '📍 Usa la mia posizione'}
            </button>
            {wx && (
              <button className="secondary" onClick={() => setSearching(false)}>
                Annulla
              </button>
            )}
          </div>
        </>
      )}
      {error && <p className="hint warn">{error}</p>}

      <label className="switch-row">
        <span>Alterna con l’orologio</span>
        <input type="checkbox" role="switch" checked={mx.alt !== false} onChange={(e) => onChange({ alt: e.target.checked })} />
      </label>
    </section>
  )
}
