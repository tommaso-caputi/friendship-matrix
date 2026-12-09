import { useState } from 'react'
import type { Network } from './ble'
import { signal } from './time'

const NAME_MAX = 10 // in grande, sugli altri dispositivi, ci stanno 10 lettere

// Il font del display non ha le lettere accentate: "Niccolò" diventa "Niccolo".
function cleanName(s: string) {
  return s
    .normalize('NFD')
    .replace(/[\u0300-\u036f]/g, '')
    .replace(/[^\x20-\x7e]/g, '')
    .replace(/\s+/g, ' ')
    .slice(0, NAME_MAX)
}

type Props = {
  currentName: string
  onRename: (name: string) => void
  currentSsid: string
  nets: Network[] | null
  scanning: boolean
  onScan: () => void
  onSave: (ssid: string, pass: string) => void
  onClose: () => void
}

// Impostazioni della matrice: il suo nome e il WiFi (nome della rete, scritto o scelto dalla lista, e password).
export function SettingsSheet({ currentName, onRename, currentSsid, nets, scanning, onScan, onSave, onClose }: Props) {
  const [name, setName] = useState(cleanName(currentName))
  const [renamed, setRenamed] = useState(false)
  const newName = name.trim()
  const [ssid, setSsid] = useState(currentSsid)
  const [pass, setPass] = useState('')
  const [show, setShow] = useState(false)

  const valid = ssid.trim().length > 0 && (pass.length === 0 || pass.length >= 8)

  return (
    <div className="sheet-backdrop" onClick={onClose}>
      <div className="sheet" onClick={(e) => e.stopPropagation()}>
        <div className="grabber" />
        <h2>Impostazioni</h2>

        <h3>Nome della matrice</h3>
        <form
          className="name-row"
          onSubmit={(e) => {
            e.preventDefault()
            if (!newName || newName === currentName) return
            onRename(newName)
            setRenamed(true)
          }}
        >
          <input
            value={name}
            maxLength={NAME_MAX}
            placeholder="es. Tommaso"
            aria-label="Nome della matrice"
            onChange={(e) => {
              setName(cleanName(e.target.value))
              setRenamed(false)
            }}
          />
          <button type="submit" className="primary" disabled={!newName || newName === currentName}>
            Salva
          </button>
        </form>
        <p className="hint">
          {renamed && newName === currentName
            ? '✓ Nome salvato: lo vedono già tutti, lampade e matrici del gruppo.'
            : 'Compare sulle lampade e sulle matrici degli amici quando tocchi il cuore (“... ti pensa”), max 10 lettere.'}
        </p>

        <h3>WiFi</h3>
        <p className="hint">La matrice salva questi dati, si riavvia e si collega alla rete.</p>

        <label>
          Nome della rete (SSID)
          <input value={ssid} autoCapitalize="off" autoCorrect="off" onChange={(e) => setSsid(e.target.value)} />
        </label>

        <button className="ghost left" disabled={scanning} onClick={onScan}>
          {scanning ? 'Cerco le reti…' : 'Cerca le reti vicine alla matrice'}
        </button>
        {nets && (
          <ul className="nets">
            {nets.length === 0 && <li className="empty">Nessuna rete trovata</li>}
            {nets.map((n) => (
              <li key={n.s}>
                <button className={n.s === ssid ? 'selected' : ''} onClick={() => setSsid(n.s)}>
                  <span>{n.s}</span>
                  <span className="hint">
                    {n.l ? '🔒 ' : ''}
                    {signal(n.r).replace('segnale ', '')}
                  </span>
                </button>
              </li>
            ))}
          </ul>
        )}

        <label>
          Password
          <div className="pass">
            <input type={show ? 'text' : 'password'} value={pass} autoCapitalize="off" autoCorrect="off" onChange={(e) => setPass(e.target.value)} />
            <button type="button" className="ghost" onClick={() => setShow(!show)}>
              {show ? 'Nascondi' : 'Mostra'}
            </button>
          </div>
        </label>
        {pass.length > 0 && pass.length < 8 && <p className="hint warn">Le password WiFi hanno almeno 8 caratteri.</p>}

        <button className="primary" disabled={!valid} onClick={() => onSave(ssid.trim(), pass)}>
          Salva e riavvia la matrice
        </button>
      </div>
    </div>
  )
}
