import { Link } from 'react-router-dom';
import { Logo } from '../components/Logo';

export function NotFound() {
  return (
    <div className="notfound">
      <Logo />
      <h1>404</h1>
      <p>This page does not exist.</p>
      <Link to="/" className="btn btn-primary">
        Back to home
      </Link>
    </div>
  );
}
