// Guida all'uso dell'app: diversa prima e dopo il collegamento Bluetooth.
export function HelpSheet({ connected, onClose }: { connected: boolean; onClose: () => void }) {
  return (
    <div className="sheet-backdrop" onClick={onClose}>
      <div className="sheet help" role="dialog" aria-label="Come si usa" onClick={(e) => e.stopPropagation()}>
        <div className="grabber" />
        <h2>Come si usa</h2>
        {connected ? <AfterConnect /> : <BeforeConnect />}
        <button className="primary" onClick={onClose}>
          Ho capito
        </button>
      </div>
    </div>
  )
}

function BeforeConnect() {
  return (
    <>
      <h3>Collegarsi alla matrice</h3>
      <ol>
        <li>Accendi la matrice (cavo USB) e tienila vicino al telefono.</li>
        <li>
          Tocca <b>Collegati alla matrice</b> e scegli il suo nome nella lista (es. “Matrice a1b2c3”, o il nome che le hai
          dato).
        </li>
        <li>Quando è collegata l'icona del Bluetooth in alto diventa blu.</li>
      </ol>
      <p className="hint">La volta dopo l'app prova a ricollegarsi da sola all'ultima matrice usata.</p>

      <h3>Quale browser</h3>
      <p>
        Su <b>iPhone</b> apri questa pagina dentro <b>Bluefy</b> (gratis sull'App Store): Safari e Chrome per iPhone non
        hanno il Bluetooth. Su <b>Android e Mac</b> va bene Chrome.
      </p>

      <h3>Se la matrice non compare</h3>
      <ul>
        <li>Controlla che il Bluetooth del telefono sia acceso e che il browser abbia il permesso di usarlo.</li>
        <li>Una matrice alla volta: se è già collegata a un altro telefono, scollegala da lì.</li>
        <li>Stacca e riattacca il cavo della matrice, aspetta qualche secondo e riprova.</li>
      </ul>

      <h3>Prima accensione</h3>
      <p>
        Se il display dice <b>Configura il WiFi</b>, collegati e poi tocca la <b>rotellina</b> in alto per scegliere rete e
        password: senza internet la matrice fa solo da orologio e testo.
      </p>
    </>
  )
}

function AfterConnect() {
  return (
    <>
      <h3>Le icone in alto</h3>
      <ul>
        <li>
          <b>WiFi</b>: verde = connessa, gialla = si sta connettendo, rossa = errore, grigia = nessuna rete.
        </li>
        <li>
          <b>Bluetooth</b> blu = app collegata; toccala per scollegarti.
        </li>
        <li>
          <b>Rotellina</b>: nome della matrice (max 10 lettere, lo vedono gli amici) e WiFi.
        </li>
      </ul>

      <h3>Il cuore</h3>
      <p>
        Toccalo per mandare un segnale a tutte le matrici e le lampade del gruppo: sulle loro compare “<i>il tuo nome</i> ti
        pensa”. Serve che la matrice sia connessa a internet. Sotto vedi chi è online.
      </p>

      <h3>Matrice</h3>
      <ul>
        <li>
          <b>Orologio</b>: ora e minuti (giusti quando la matrice è online).
        </li>
        <li>
          <b>Testo</b>: scrivi e tocca <b>Mostra</b> per vederlo sulla tua; <b>Invia alle altre matrici</b> lo fa scorrere
          tre volte sulle altre.
        </li>
        <li>
          <b>Disegno</b>: tocca o trascina sui LED con matita e gomma; la matrice cambia mentre disegni. Puoi inviarlo alle
          altre (resta 10 secondi).
        </li>
        <li>
          <b>Spenta</b>: i segnali in arrivo si vedono lo stesso.
        </li>
      </ul>
      <p className="hint">Il cursore Luminosità regola i LED; con un testo lungo compare anche la Velocità.</p>

      <h3>Ultimi segnali</h3>
      <p>Il registro dei segnali e dei messaggi mandati (↑) e ricevuti (↓), anche quando l'app era chiusa.</p>

      <h3>Sulla matrice, senza app</h3>
      <ul>
        <li>
          <b>Tocco breve</b> sul cuore in alto: manda un segnale.
        </li>
        <li>
          <b>Tocco lungo</b> (~1 s): spegne o riaccende la matrice.
        </li>
        <li>
          <b>Tieni premuto 10 s</b>: cancella il WiFi (poi si riconfigura da qui).
        </li>
      </ul>
    </>
  )
}
