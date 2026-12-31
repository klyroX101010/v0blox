import { Link } from 'react-router-dom';
import { useAuth } from '../auth/AuthContext';
import { Logo } from '../components/Logo';

const liveFeatures = [
  {
    title: 'Accounts that are safe by default',
    body: 'Passwords are hashed with Argon2id. Session tokens are stored as one-way hashes, in HttpOnly cookies.',
    icon: 'shield',
  },
  {
    title: 'A profile that is yours',
    body: 'Pick a display name, write a bio and choose your avatar colour. Your public profile shows only what you choose.',
    icon: 'user',
  },
  {
    title: 'Built on a C++ engine core',
    body: 'The backend is modern C++20 with an async network stack, a real database and a tested HTTP API.',
    icon: 'bolt',
  },
];

const roadmap = [
  { title: '3D worlds', body: 'A real-time 3D engine and a game client to play in worlds made by the community.' },
  { title: 'Creator Studio', body: 'Place objects, build terrain and add scripts in a browser-based editor.' },
  { title: 'Multiplayer', body: 'Dedicated servers, matchmaking and smooth player sync.' },
  { title: 'Marketplace', body: 'Buy and sell avatar items, with creator earnings and an item economy.' },
  { title: 'Friends and chat', body: 'Friend lists, groups, private messages and moderated chat.' },
];

function FeatureIcon({ name }: { name: string }) {
  const common = { width: 22, height: 22, viewBox: '0 0 24 24', fill: 'none', stroke: 'currentColor', strokeWidth: 1.8, strokeLinecap: 'round' as const, strokeLinejoin: 'round' as const };
  if (name === 'shield') {
    return (
      <svg {...common} aria-hidden="true">
        <path d="M12 3l7 3v6c0 4.2-2.9 7.6-7 9-4.1-1.4-7-4.8-7-9V6z" />
        <path d="M9 12l2 2 4-4" />
      </svg>
    );
  }
  if (name === 'user') {
    return (
      <svg {...common} aria-hidden="true">
        <circle cx="12" cy="8" r="4" />
        <path d="M4 21c0-4 3.6-6.5 8-6.5s8 2.5 8 6.5" />
      </svg>
    );
  }
  return (
    <svg {...common} aria-hidden="true">
      <path d="M13 2L4 14h7l-1 8 9-12h-7z" />
    </svg>
  );
}

export function Landing() {
  const { user } = useAuth();

  return (
    <div className="landing">
      <header className="landing-nav">
        <Logo />
        <nav className="landing-links" aria-label="Main">
          <a href="#live">What is live</a>
          <a href="#roadmap">Roadmap</a>
        </nav>
        <div className="landing-actions">
          {user ? (
            <Link to="/home" className="btn btn-primary btn-sm">
              Open dashboard
            </Link>
          ) : (
            <>
              <Link to="/login" className="btn btn-ghost btn-sm">
                Sign in
              </Link>
              <Link to="/register" className="btn btn-primary btn-sm">
                Create account
              </Link>
            </>
          )}
        </div>
      </header>

      <main>
        <section className="hero">
          <div className="hero-glow" aria-hidden="true" />
          <span className="pill">Alpha &middot; Phase 1-2 foundation live</span>
          <h1>
            Play. Build. <span className="text-gradient">Share.</span>
          </h1>
          <p className="hero-lead">
            v0blox is a new platform for user-made 3D worlds. Create an account today, claim your username and shape your
            profile while the world builder and multiplayer are on the way.
          </p>
          <div className="hero-cta">
            {user ? (
              <>
                <Link to="/home" className="btn btn-primary btn-lg">
                  Open your dashboard
                </Link>
                <Link to="/home" className="btn btn-ghost btn-lg">
                  Edit profile
                </Link>
              </>
            ) : (
              <>
                <Link to="/register" className="btn btn-primary btn-lg">
                  Create your account
                </Link>
                <Link to="/login" className="btn btn-ghost btn-lg">
                  Sign in
                </Link>
              </>
            )}
          </div>
          <p className="hero-note">Free to join. Your first username is yours to claim.</p>
        </section>

        <section id="live" className="section">
          <div className="section-head">
            <span className="eyebrow">Available now</span>
            <h2>What works today</h2>
            <p>These features are built, tested and live in the current alpha.</p>
          </div>
          <div className="feature-grid">
            {liveFeatures.map((feature) => (
              <article key={feature.title} className="card feature-card">
                <span className="feature-icon">
                  <FeatureIcon name={feature.icon} />
                </span>
                <h3>{feature.title}</h3>
                <p>{feature.body}</p>
              </article>
            ))}
          </div>
        </section>

        <section id="roadmap" className="section">
          <div className="section-head">
            <span className="eyebrow">In development</span>
            <h2>On the roadmap</h2>
            <p>Planned features. None of these are available yet, and nothing here is a placeholder for a finished feature.</p>
          </div>
          <div className="roadmap-grid">
            {roadmap.map((item) => (
              <article key={item.title} className="card roadmap-card">
                <div className="roadmap-card-head">
                  <h3>{item.title}</h3>
                  <span className="badge badge-soon">Coming soon</span>
                </div>
                <p>{item.body}</p>
              </article>
            ))}
          </div>
        </section>
      </main>

      <footer className="landing-footer">
        <Logo />
        <p>v0blox alpha &middot; built with C++20, Asio and React</p>
      </footer>
    </div>
  );
}
