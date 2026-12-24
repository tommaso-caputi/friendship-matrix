import { useEffect, useState } from 'react'
import { fetchDetails, weatherLabel, type WeatherDetails } from './weather'

const REFRESH_MS = 15 * 60 * 1000 // come la matrice
const num = (v: number, digits = 1) => v.toLocaleString('it-IT', { maximumFractionDigits: digits })

// Valori del meteo della citta' scelta, scaricati dal telefono. Va montato con key = coordinate.
export function WeatherValues({ lat, lon }: { lat: number; lon: number }) {
  const [w, setW] = useState<WeatherDetails | null>(null)
  const [failed, setFailed] = useState(false)
  const [attempt, setAttempt] = useState(0)

  useEffect(() => {
    const ctrl = new AbortController()
    const load = () =>
      fetchDetails(lat, lon, ctrl.signal)
        .then((d) => {
          setW(d)
          setFailed(false)
        })
        .catch(() => {
          if (!ctrl.signal.aborted) setFailed(true)
        })
    load()
    const t = window.setInterval(load, REFRESH_MS)
    return () => {
      window.clearInterval(t)
      ctrl.abort()
    }
  }, [lat, lon, attempt])

  return (
    <>
      {!w && !failed && <p className="hint">Leggo i valori…</p>}
      {w && (
        <>
          <p className="wx-now">
            <b>{num(w.temp)}°</b> {weatherLabel(w.code, w.day)}
          </p>
          <dl className="facts">
            <dt>Percepita</dt>
            <dd>{num(w.feels)}°</dd>
            <dt>Oggi</dt>
            <dd>
              min {num(w.min)}° · max {num(w.max)}°
            </dd>
            <dt>Umidità</dt>
            <dd>{num(w.humidity, 0)}%</dd>
            <dt>Vento</dt>
            <dd>{num(w.wind, 0)} km/h</dd>
            <dt>Pioggia adesso</dt>
            <dd>{num(w.rain)} mm</dd>
            {w.rainChance !== null && (
              <>
                <dt>Probabilità oggi</dt>
                <dd>{num(w.rainChance, 0)}%</dd>
              </>
            )}
          </dl>
        </>
      )}
      {failed && (
        <div className="row">
          <p className="hint warn">{w ? 'Valori non aggiornati' : 'Valori non disponibili'}: il telefono è connesso a internet?</p>
          <button className="ghost" onClick={() => setAttempt((a) => a + 1)}>
            Riprova
          </button>
        </div>
      )}
    </>
  )
}
