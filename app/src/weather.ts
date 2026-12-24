// Meteo sulla matrice: icone (identiche a quelle del firmware, firmware/matrice/matrix.cpp),
// anteprima e ricerca della citta' (Open-Meteo, gratis e senza chiave).
import type { WeatherInfo, WeatherPlace } from './ble'
import { columns } from './matrixText'

const COLS = 32
const WX_GAP = 4 // colonne vuote tra icona e temperatura (uguale nel firmware)
type Icon = readonly string[]

const SUN: Icon = ['...#....', '.#...#..', '..###...', '#.###.#.', '..###...', '.#...#..', '...#....', '........']
const MOON: Icon = ['..###...', '.##.....', '##......', '##......', '##......', '.##...#.', '..####..', '........']
const PARTLY: Icon = ['.....#..', '...#...#', '....###.', '..##.##.', '.#####..', '#######.', '.#####..', '........']
const PARTLY_NIGHT: Icon = ['.....##.', '......#.', '...##..#', '..####..', '.######.', '########', '.######.', '........']
const CLOUD: Icon = ['........', '...##...', '..####..', '.######.', '########', '########', '.######.', '........']
const FOG: Icon = ['........', '######..', '........', '.######.', '........', '..######', '........', '######..']
const RAIN_A: Icon = ['...##...', '.######.', '########', '.######.', '........', '.#..#..#', '........', '#..#..#.']
const RAIN_B: Icon = ['...##...', '.######.', '########', '.######.', '........', '#..#..#.', '........', '.#..#..#']
const SNOW_A: Icon = ['#..#..#.', '.#.#.#..', '..###...', '#######.', '..###...', '.#.#.#..', '#..#..#.', '........']
const SNOW_B: Icon = ['...#....', '.#.#.#..', '..###...', '.#####..', '..###...', '.#.#.#..', '...#....', '........']
const STORM_A: Icon = ['...##...', '.######.', '########', '.######.', '....#...', '...##...', '....#...', '...#....']
const STORM_B: Icon = ['...##...', '.######.', '########', '.######.', '........', '........', '........', '........']

// Codice WMO -> due fotogrammi (uguali se l'icona e' ferma), come weatherIcon() nel firmware.
function icon(code: number, day: boolean): [Icon, Icon] {
  if (code <= 1) return day ? [SUN, SUN] : [MOON, MOON]
  if (code === 2) return day ? [PARTLY, PARTLY] : [PARTLY_NIGHT, PARTLY_NIGHT]
  if (code === 3) return [CLOUD, CLOUD]
  if (code === 45 || code === 48) return [FOG, FOG]
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return [SNOW_A, SNOW_B]
  if (code >= 95) return [STORM_A, STORM_B]
  if (code >= 51) return [RAIN_A, RAIN_B]
  return [CLOUD, CLOUD]
}

export function hasData(wx?: WeatherInfo | Record<string, never>): wx is WeatherInfo & { t: number; c: number } {
  return !!wx && 't' in wx && typeof wx.t === 'number' && typeof wx.c === 'number'
}

// 32 colonne della matrice in modalita' Meteo: icona a sinistra, temperatura centrata a destra.
// second = secondo fotogramma dell'icona (cambia ogni mezzo secondo, come sulla matrice).
export function weatherCols(wx: WeatherInfo | Record<string, never> | undefined, second: boolean): number[] {
  const ok = hasData(wx)
  const [a, b] = icon(ok ? wx.c : 3, ok ? wx.day !== false : true)
  // icona e numero come un blocco unico centrato, con WX_GAP colonne vuote in mezzo (come nel firmware);
  // conta la larghezza vera dell'icona (le colonne accese in almeno uno dei due fotogrammi)
  let left = 8
  let right = -1
  for (const f of [a, b])
    for (let y = 0; y < 8; y++)
      for (let x = 0; x < 8; x++)
        if (f[y][x] === '#') {
          left = Math.min(left, x)
          right = Math.max(right, x)
        }
  const iconW = right - left + 1
  const t = columns(ok ? `${wx.t}°` : '--°')
  const x0 = Math.floor((COLS - (iconW + WX_GAP + t.length)) / 2)
  const rows = second ? b : a
  const cols = Array(COLS).fill(0)
  for (let y = 0; y < 8; y++) for (let x = left; x <= right; x++) if (rows[y][x] === '#') cols[x0 + x - left] |= 1 << y
  t.forEach((c, i) => (cols[x0 + iconW + WX_GAP + i] = c))
  return cols
}

export function weatherLabel(code: number, day = true): string {
  if (code === 0) return day ? 'Sereno' : 'Sereno (notte)'
  if (code === 1) return 'Quasi sereno'
  if (code === 2) return 'Poco nuvoloso'
  if (code === 3) return 'Coperto'
  if (code === 45 || code === 48) return 'Nebbia'
  if (code >= 51 && code <= 57) return 'Pioggerella'
  if (code >= 61 && code <= 67) return 'Pioggia'
  if (code >= 71 && code <= 77) return 'Neve'
  if (code >= 80 && code <= 82) return 'Rovesci'
  if (code === 85 || code === 86) return 'Rovesci di neve'
  if (code >= 95) return 'Temporale'
  return 'Nuvoloso'
}

export type PlaceResult = WeatherPlace & { detail: string }

// Ricerca della citta' per nome (Open-Meteo geocoding), risultati in italiano.
export async function searchPlaces(name: string, signal?: AbortSignal): Promise<PlaceResult[]> {
  const url = `https://geocoding-api.open-meteo.com/v1/search?name=${encodeURIComponent(name)}&count=6&language=it&format=json`
  const res = await fetch(url, { signal })
  if (!res.ok) throw new Error(`HTTP ${res.status}`)
  const data = (await res.json()) as {
    results?: { name: string; latitude: number; longitude: number; admin1?: string; country?: string }[]
  }
  return (data.results ?? []).map((r) => ({
    place: r.name.slice(0, 30),
    lat: +r.latitude.toFixed(4),
    lon: +r.longitude.toFixed(4),
    detail: [r.admin1, r.country].filter(Boolean).join(', '),
  }))
}

// Posizione del telefono (chiede il permesso). Il nome resta generico: senza un servizio in piu' non si sa la citta'.
export function currentPlace(): Promise<WeatherPlace> {
  return new Promise((resolve, reject) => {
    if (!navigator.geolocation) return reject(new Error('Posizione non disponibile in questo browser'))
    navigator.geolocation.getCurrentPosition(
      (p) => resolve({ place: 'Qui', lat: +p.coords.latitude.toFixed(4), lon: +p.coords.longitude.toFixed(4) }),
      (e) => reject(new Error(e.code === e.PERMISSION_DENIED ? 'Permesso per la posizione negato' : 'Posizione non trovata')),
      { timeout: 10_000, maximumAge: 600_000 },
    )
  })
}

// Valori dettagliati per l'app: li scarica il telefono (la matrice conosce solo temperatura e icona).
export type WeatherDetails = {
  temp: number
  feels: number
  code: number
  day: boolean
  humidity: number // %
  wind: number // km/h
  rain: number // mm nell'ultimo intervallo
  max: number
  min: number
  rainChance: number | null // % massima di oggi
}

export async function fetchDetails(lat: number, lon: number, signal?: AbortSignal): Promise<WeatherDetails> {
  const url =
    `https://api.open-meteo.com/v1/forecast?latitude=${lat}&longitude=${lon}&timezone=auto&forecast_days=1` +
    '&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,precipitation,weather_code,is_day' +
    '&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max'
  const res = await fetch(url, { signal })
  if (!res.ok) throw new Error(`HTTP ${res.status}`)
  const { current: c, daily: d } = await res.json()
  return {
    temp: c.temperature_2m,
    feels: c.apparent_temperature,
    code: c.weather_code,
    day: c.is_day === 1,
    humidity: c.relative_humidity_2m,
    wind: c.wind_speed_10m,
    rain: c.precipitation,
    max: d.temperature_2m_max[0],
    min: d.temperature_2m_min[0],
    rainChance: d.precipitation_probability_max[0] ?? null,
  }
}
