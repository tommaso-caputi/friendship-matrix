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
      <h3>Collegarsi al display</h3>
      <ol>
        <li>Accendi il display (cavo USB) e tienilo vicino al telefono.</li>
        <li>
          Tocca <b>Collegati al display</b> e scegli il suo nome nella lista (es. “Display a1b2c3”, o il nome che gli hai
          dato).
        </li>
        <li>Quando è collegato l'icona del Bluetooth in alto diventa blu.</li>
      </ol>
      <p className="hint">La volta dopo l'app prova a ricollegarsi da sola all'ultimo display usato.</p>

      <h3>Quale browser</h3>
      <p>
        Su <b>iPhone</b> apri questa pagina dentro <b>Bluefy</b> (gratis sull'App Store): Safari e Chrome per iPhone non
        hanno il Bluetooth. Su <b>Android e Mac</b> va bene Chrome.
      </p>

      <h3>Se il display non compare</h3>
      <ul>
        <li>Controlla che il Bluetooth del telefono sia acceso e che il browser abbia il permesso di usarlo.</li>
        <li>Un display alla volta: se è già collegato a un altro telefono, scollegalo da lì.</li>
        <li>Stacca e riattacca il cavo del display, aspetta qualche secondo e riprova.</li>
      </ul>

      <h3>Prima accensione</h3>
      <p>
        Se lo schermino in alto dice <b>Configura il WiFi</b>, collegati e poi tocca la <b>rotellina</b> in alto per scegliere rete e
        password: senza internet il display fa solo da orologio e testo.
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
          <b>Rotellina</b>: nome del display (max 10 lettere, lo vedono gli amici) e WiFi.
        </li>
      </ul>

      <h3>Le schede in basso</h3>
      <ul>
        <li>
          <b>Home</b>: il cuore grande. Toccalo per mandare un segnale a tutti i display e le lampade del gruppo: su di loro
          compare “<i>il tuo nome</i> ti pensa”. Serve che il display sia connesso a internet. Sotto vedi chi è online e cosa
          mostra adesso il tuo display.
        </li>
        <li>
          <b>Display</b>: cosa mostra quando non arrivano segnali, e la luminosità.
        </li>
        <li>
          <b>Disegna</b>: il disegno a schermo intero, da mandare anche agli amici.
        </li>
        <li>
          <b>Gioca</b>: dinosauro, torre, flappy e riflessi (una sfida tra due display: si accetta e si gioca toccando il cuore). Negli altri va bene anche il tasto grande dell'app; tienilo premuto per uscire. I record
          sono condivisi: se qualcuno batte quello di tutti, gli altri display lo annunciano.
        </li>
        <li>
          <b>Registro</b>: i segnali e i messaggi mandati (↑) e ricevuti (↓), anche quando l'app era chiusa. Il pallino rosso
          conta quelli nuovi.
        </li>
      </ul>

      <h3>Cosa mostra il display</h3>
      <ul>
        <li>
          <b>Orologio</b>: ora e minuti (giusti quando il display è online).
        </li>
        <li>
          <b>Meteo</b>: icona e temperatura della città scelta (cercala per nome o usa la posizione del telefono). La
          display lo aggiorna da solo ogni 15 minuti; se vuoi si alterna con l'orologio.
        </li>
        <li>
          <b>Testo</b>: scrivi e tocca <b>Mostra</b> per vederlo sul tuo; <b>Invia agli altri display</b> lo fa scorrere
          tre volte sugli altri.
        </li>
        <li>
          <b>Disegno</b>: il tuo disegno, fatto nella scheda Disegna.
        </li>
        <li>
          <b>Timer</b>: conto alla rovescia o pomodoro (lavoro e pausa alternati). Va avanti anche se chiudi l'app; alla fine
          il display lampeggia, senza suono, e poi torna a quello che mostrava.
        </li>
        <li>
          <b>Spento</b>: i segnali in arrivo si vedono lo stesso.
        </li>
      </ul>

      <h3>Modalità notte</h3>
      <p>
        In fondo alla scheda Display: scegli gli orari e se i LED devono andare al minimo o spegnersi. Segnali e messaggi si
        vedono lo stesso, con poca luce. Se sono spenti, un <b>tocco lungo</b> sul cuore li riaccende fino a fine notte.
      </p>

      <h3>Disegnare</h3>
      <p>
        Tocca <b>Disegna a schermo intero</b> e gira il telefono in orizzontale: funziona anche con il blocco della rotazione.
        Tocca o trascina il dito sui LED con matita e gomma; <b>Annulla</b> torna indietro di un tratto. Il display cambia
        mentre disegni. Con <b>Invia</b> lo mandi agli altri display (resta 10 secondi).
      </p>

      <h3>Sul display, senza app</h3>
      <ul>
        <li>
          <b>Tocco breve</b> sul cuore in alto: manda un segnale (se lampeggia l'avviso del timer, toglie solo quello).
        </li>
        <li>
          <b>Tocco lungo</b> (~1 s): spegne o riaccende i LED.
        </li>
        <li>
          <b>Tieni premuto 10 s</b>: cancella il WiFi (poi si riconfigura da qui).
        </li>
      </ul>
    </>
  )
}
