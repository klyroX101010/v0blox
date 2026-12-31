export function Spinner({ label }: { label?: string }) {
  return (
    <span className="spinner-wrap" role="status" aria-live="polite">
      <span className="spinner" aria-hidden="true" />
      {label ? <span className="spinner-label">{label}</span> : null}
    </span>
  );
}

export function FullPageLoader({ label }: { label: string }) {
  return (
    <div className="fullpage-loader">
      <Spinner label={label} />
    </div>
  );
}
