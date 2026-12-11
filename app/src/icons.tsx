// Icone disegnate a mano (SVG), cosi' non serve nessuna libreria.
import type { WifiState } from './ble'

const svgProps = { viewBox: '0 0 24 24', fill: 'none', stroke: 'currentColor', strokeWidth: 2, strokeLinecap: 'round', strokeLinejoin: 'round' } as const

export function BluetoothIcon({ on, onClick, disabled }: { on: boolean; onClick: () => void; disabled?: boolean }) {
  return (
    <button
      className={'badge' + (on ? ' bt-on' : '')}
      title={on ? 'Bluetooth collegato' : 'Bluetooth non collegato'}
      aria-label={on ? 'Scollega il Bluetooth' : 'Collega via Bluetooth'}
      disabled={disabled}
      onClick={onClick}
    >
      <svg {...svgProps} width="20" height="20">
        <path d="M7 7l10 10-5 5V2l5 5L7 17" />
        {!on && <path d="M3 3l18 18" />}
      </svg>
    </button>
  )
}

export function WifiGlyph({ off, size = 20 }: { off?: boolean; size?: number }) {
  return (
    <svg {...svgProps} width={size} height={size}>
      <path d="M2 8.8a15 15 0 0 1 20 0" />
      <path d="M5 12.6a10 10 0 0 1 14 0" />
      <path d="M8.5 16.4a5 5 0 0 1 7 0" />
      <circle cx="12" cy="20" r="1" fill="currentColor" />
      {off && <path d="M3 3l18 18" />}
    </svg>
  )
}

// Pastiglia con icona WiFi + nome della rete (solo indicatore).
export function WifiBadge({ wifi, ssid }: { wifi: WifiState; ssid: string }) {
  const label = wifi === 'none' || !ssid ? 'Nessun WiFi' : ssid
  const title = { ok: 'connessa', connecting: 'connessione…', fail: 'non riesce a collegarsi', none: 'non configurato' }[wifi]
  return (
    <span className={`badge pill wifi-${wifi}`} title={`WiFi ${title}`}>
      <WifiGlyph off={wifi === 'none' || wifi === 'fail'} size={18} />
      <span className="pill-text">{label}</span>
    </span>
  )
}

export function GearIcon() {
  return (
    <svg {...svgProps} width="20" height="20">
      <circle cx="12" cy="12" r="3" />
      <path d="M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.8-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1.1-1.5 1.7 1.7 0 0 0-1.8.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.8 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1.1 1.7 1.7 0 0 0-.3-1.8l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.8.3H9a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.8-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.8V9a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z" />
    </svg>
  )
}

export function HelpIcon() {
  return (
    <svg {...svgProps} width="20" height="20">
      <circle cx="12" cy="12" r="9.5" />
      <path d="M9.2 9.3a2.9 2.9 0 0 1 5.6 1c0 1.9-2.8 2.5-2.8 4.2" />
      <circle cx="12" cy="17.6" r="0.6" fill="currentColor" />
    </svg>
  )
}
