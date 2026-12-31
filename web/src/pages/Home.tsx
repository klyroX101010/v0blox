import { useEffect, useState, type FormEvent } from 'react';
import { useNavigate } from 'react-router-dom';
import { ApiError } from '../api/client';
import { useAuth } from '../auth/AuthContext';
import { Avatar } from '../components/Avatar';
import { Logo } from '../components/Logo';
import { Spinner } from '../components/Spinner';

const avatarPresets = ['#6366F1', '#8B5CF6', '#EC4899', '#EF4444', '#F97316', '#F59E0B', '#22C55E', '#14B8A6', '#0EA5E9', '#64748B'];

const upcomingModules = [
  { title: 'Discover', body: 'Browse and search worlds made by the community.' },
  { title: 'Creator Studio', body: 'Build 3D worlds in your browser and publish them.' },
  { title: 'Marketplace', body: 'Buy, sell and trade avatar items.' },
  { title: 'Friends & Chat', body: 'Add friends, join groups and talk in real time.' },
];

function formatDate(iso: string): string {
  const date = new Date(iso);
  if (Number.isNaN(date.getTime())) return iso;
  return date.toLocaleDateString(undefined, { year: 'numeric', month: 'long', day: 'numeric' });
}

function formatDateTime(iso: string): string {
  const date = new Date(iso);
  if (Number.isNaN(date.getTime())) return iso;
  return date.toLocaleString(undefined, { year: 'numeric', month: 'short', day: 'numeric', hour: '2-digit', minute: '2-digit' });
}

export function Home() {
  const { user, expiresAt, logout, updateProfile } = useAuth();
  const navigate = useNavigate();

  const [displayName, setDisplayName] = useState(user?.displayName ?? '');
  const [bio, setBio] = useState(user?.bio ?? '');
  const [avatarColor, setAvatarColor] = useState(user?.avatarColor ?? '#6366F1');
  const [saving, setSaving] = useState(false);
  const [saveError, setSaveError] = useState<string | null>(null);
  const [fieldErrors, setFieldErrors] = useState<Record<string, string>>({});
  const [savedAt, setSavedAt] = useState<string | null>(null);
  const [loggingOut, setLoggingOut] = useState(false);

  // If the user changes (e.g. after a save or re-login), reset the form to the server state.
  const userId = user?.id;
  useEffect(() => {
    if (!user) return;
    setDisplayName(user.displayName);
    setBio(user.bio);
    setAvatarColor(user.avatarColor);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [userId]);

  if (!user) return null;

  const dirty = displayName !== user.displayName || bio !== user.bio || avatarColor !== user.avatarColor;

  async function onSave(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setSaving(true);
    setSaveError(null);
    setFieldErrors({});
    setSavedAt(null);
    try {
      await updateProfile({ displayName, bio, avatarColor });
      setSavedAt(new Date().toLocaleTimeString(undefined, { hour: '2-digit', minute: '2-digit', second: '2-digit' }));
    } catch (err) {
      if (err instanceof ApiError) {
        setSaveError(err.message);
        setFieldErrors(err.fields);
      } else {
        setSaveError('Could not save your profile. Try again.');
      }
    } finally {
      setSaving(false);
    }
  }

  async function onLogout() {
    setLoggingOut(true);
    try {
      await logout();
      navigate('/', { replace: true });
    } finally {
      setLoggingOut(false);
    }
  }

  return (
    <div className="app-shell">
      <aside className="sidebar">
        <div className="sidebar-top">
          <Logo to="/home" />
        </div>
        <nav className="sidebar-nav" aria-label="Dashboard">
          <span className="sidebar-label">Play</span>
          <a className="sidebar-item sidebar-item-active" href="#overview" aria-current="page">
            <span className="sidebar-dot" aria-hidden="true" />
            Overview
          </a>
          {upcomingModules.slice(0, 2).map((module) => (
            <span key={module.title} className="sidebar-item sidebar-item-disabled" aria-disabled="true">
              {module.title}
              <span className="badge badge-soon">Soon</span>
            </span>
          ))}
          <span className="sidebar-label">Social</span>
          {upcomingModules.slice(2).map((module) => (
            <span key={module.title} className="sidebar-item sidebar-item-disabled" aria-disabled="true">
              {module.title}
              <span className="badge badge-soon">Soon</span>
            </span>
          ))}
        </nav>
        <div className="sidebar-footer">
          <div className="sidebar-user">
            <Avatar displayName={user.displayName} color={user.avatarColor} size="sm" />
            <div className="sidebar-user-text">
              <strong>{user.displayName}</strong>
              <span>@{user.username}</span>
            </div>
          </div>
          <button className="btn btn-ghost btn-sm btn-block" onClick={onLogout} disabled={loggingOut} type="button">
            {loggingOut ? 'Signing out...' : 'Sign out'}
          </button>
        </div>
      </aside>

      <div className="app-main">
        <header className="topbar">
          <div>
            <h1>Welcome back, {user.displayName}</h1>
            <p className="topbar-sub">This is your v0blox dashboard.</p>
          </div>
          <div className="topbar-user">
            <span className={`role-badge role-${user.role}`}>{user.role}</span>
            <Avatar displayName={user.displayName} color={user.avatarColor} />
          </div>
        </header>

        <main className="content" id="overview">
          <section className="overview-grid">
            <article className="card profile-card">
              <div className="card-head">
                <div>
                  <h2>Your profile</h2>
                  <p className="card-sub">Changes are saved to your account right away.</p>
                </div>
                <Avatar displayName={displayName || user.displayName} color={avatarColor} size="lg" />
              </div>

              <form className="form" onSubmit={onSave} noValidate>
                {saveError ? (
                  <div className="alert alert-error" role="alert">
                    {saveError}
                  </div>
                ) : null}
                {savedAt ? (
                  <div className="alert alert-success" role="status">
                    Profile saved at {savedAt}.
                  </div>
                ) : null}

                <label className="field">
                  <span className="field-label">Display name</span>
                  <input
                    className="input"
                    type="text"
                    value={displayName}
                    maxLength={40}
                    onChange={(event) => setDisplayName(event.target.value)}
                    aria-invalid={Boolean(fieldErrors.displayName)}
                  />
                  {fieldErrors.displayName ? <span className="field-error">{fieldErrors.displayName}</span> : null}
                </label>

                <label className="field">
                  <span className="field-label">Bio</span>
                  <textarea
                    className="input textarea"
                    value={bio}
                    maxLength={300}
                    rows={3}
                    placeholder="Tell other players what you build or play."
                    onChange={(event) => setBio(event.target.value)}
                    aria-invalid={Boolean(fieldErrors.bio)}
                  />
                  <span className="field-hint field-hint-row">
                    <span>{fieldErrors.bio ?? 'Up to 300 characters.'}</span>
                    <span>
                      {bio.length}/300
                    </span>
                  </span>
                </label>

                <div className="field">
                  <span className="field-label">Avatar colour</span>
                  <div className="swatches" role="group" aria-label="Avatar colour presets">
                    {avatarPresets.map((preset) => (
                      <button
                        key={preset}
                        type="button"
                        className={`swatch ${avatarColor.toUpperCase() === preset ? 'swatch-selected' : ''}`}
                        style={{ backgroundColor: preset }}
                        aria-label={`Choose colour ${preset}`}
                        aria-pressed={avatarColor.toUpperCase() === preset}
                        onClick={() => setAvatarColor(preset)}
                      />
                    ))}
                    <label className="swatch-custom" title="Custom colour">
                      <input
                        type="color"
                        value={avatarColor}
                        onChange={(event) => setAvatarColor(event.target.value.toUpperCase())}
                        aria-label="Custom avatar colour"
                      />
                    </label>
                  </div>
                  {fieldErrors.avatarColor ? <span className="field-error">{fieldErrors.avatarColor}</span> : null}
                </div>

                <div className="form-actions">
                  <button className="btn btn-primary" type="submit" disabled={saving || !dirty}>
                    {saving ? <Spinner label="Saving..." /> : dirty ? 'Save profile' : 'Saved'}
                  </button>
                  {dirty ? (
                    <button
                      className="btn btn-ghost"
                      type="button"
                      onClick={() => {
                        setDisplayName(user.displayName);
                        setBio(user.bio);
                        setAvatarColor(user.avatarColor);
                        setSaveError(null);
                        setFieldErrors({});
                      }}
                    >
                      Reset
                    </button>
                  ) : null}
                </div>
              </form>
            </article>

            <div className="side-stack">
              <article className="card">
                <h2>Account</h2>
                <dl className="meta-list">
                  <div>
                    <dt>Username</dt>
                    <dd>@{user.username}</dd>
                  </div>
                  <div>
                    <dt>Role</dt>
                    <dd className="capitalize">{user.role}</dd>
                  </div>
                  <div>
                    <dt>Member since</dt>
                    <dd>{formatDate(user.createdAt)}</dd>
                  </div>
                  <div>
                    <dt>Session expires</dt>
                    <dd>{expiresAt ? formatDateTime(expiresAt) : '—'}</dd>
                  </div>
                </dl>
              </article>

              <article className="card">
                <h2>Public profile</h2>
                <p className="card-sub">
                  Other players see your display name, bio, avatar colour and username at{' '}
                  <code>/api/v1/users/{user.username}</code>.
                </p>
                <p className="card-sub">Your email address is never shown to other players.</p>
              </article>
            </div>
          </section>

          <section className="section section-tight">
            <div className="section-head section-head-left">
              <span className="eyebrow">Not yet implemented</span>
              <h2>Next modules</h2>
              <p>These parts of the platform are on the roadmap. They are not available in this alpha build.</p>
            </div>
            <div className="upcoming-grid">
              {upcomingModules.map((module) => (
                <article key={module.title} className="card upcoming-card">
                  <div className="roadmap-card-head">
                    <h3>{module.title}</h3>
                    <span className="badge badge-soon">Coming soon</span>
                  </div>
                  <p>{module.body}</p>
                </article>
              ))}
            </div>
          </section>
        </main>
      </div>
    </div>
  );
}
