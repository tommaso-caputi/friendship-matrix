type Props = {
  title: string
  message: string
  confirm: string
  danger?: boolean
  onConfirm: () => void
  onCancel: () => void
}

// Finestra di conferma (al posto di window.confirm, che su iPhone e' brutta e in alcuni browser bloccata).
export function ConfirmDialog({ title, message, confirm, danger, onConfirm, onCancel }: Props) {
  return (
    <div className="dialog-backdrop" onClick={onCancel}>
      <div className="dialog" role="alertdialog" onClick={(e) => e.stopPropagation()}>
        <h2>{title}</h2>
        <p className="hint">{message}</p>
        <div className="dialog-buttons">
          <button className="secondary" onClick={onCancel}>
            Annulla
          </button>
          <button className={danger ? 'primary danger-fill' : 'primary'} onClick={onConfirm}>
            {confirm}
          </button>
        </div>
      </div>
    </div>
  )
}
