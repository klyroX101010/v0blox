import type { ReactNode } from 'react';
import { Link } from 'react-router-dom';
import { Logo } from './Logo';

interface AuthLayoutProps {
  title: string;
  subtitle: string;
  children: ReactNode;
  footer: ReactNode;
}

// Split-screen layout used by the sign-in and sign-up pages.
export function AuthLayout({ title, subtitle, children, footer }: AuthLayoutProps) {
  return (
    <div className="auth-page">
      <aside className="auth-aside">
        <Logo />
        <div className="auth-aside-copy">
          <span className="pill">Alpha</span>
          <h2>Your world starts here.</h2>
          <p>Create an account to build your avatar, publish worlds and play with friends.</p>
        </div>
        <ul className="auth-points">
          <li>Secure accounts with Argon2id password hashing</li>
          <li>Private sessions stored as one-way hashes</li>
          <li>Profiles you can change at any time</li>
        </ul>
        <Link to="/" className="auth-back">
          &larr; Back to home
        </Link>
      </aside>
      <main className="auth-main">
        <div className="auth-card">
          <h1>{title}</h1>
          <p className="auth-subtitle">{subtitle}</p>
          {children}
          <div className="auth-footer">{footer}</div>
        </div>
      </main>
    </div>
  );
}
