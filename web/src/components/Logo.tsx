import { Link } from 'react-router-dom';

export function Logo({ to = '/' }: { to?: string }) {
  return (
    <Link to={to} className="logo" aria-label="v0blox home">
      <span className="logo-mark" aria-hidden="true">
        <svg viewBox="0 0 32 32" width="22" height="22">
          <path d="M5 7h5l6 14 6-14h5L18 27h-4z" fill="currentColor" />
        </svg>
      </span>
      <span className="logo-word">
        v0<span>blox</span>
      </span>
    </Link>
  );
}
