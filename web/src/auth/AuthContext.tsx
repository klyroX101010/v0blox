import { createContext, useCallback, useContext, useEffect, useMemo, useState, type ReactNode } from 'react';
import { api, type LoginInput, type ProfilePatch, type RegisterInput, type User } from '../api/client';

interface AuthContextValue {
  user: User | null;
  expiresAt: string | null;
  loading: boolean;
  login: (input: LoginInput) => Promise<void>;
  register: (input: RegisterInput) => Promise<void>;
  logout: () => Promise<void>;
  updateProfile: (patch: ProfilePatch) => Promise<User>;
}

const AuthContext = createContext<AuthContextValue | null>(null);

export function AuthProvider({ children }: { children: ReactNode }) {
  const [user, setUser] = useState<User | null>(null);
  const [expiresAt, setExpiresAt] = useState<string | null>(null);
  const [loading, setLoading] = useState(true);

  // On first load, ask the backend whether the session cookie is valid.
  useEffect(() => {
    let cancelled = false;
    api
      .session()
      .then((session) => {
        if (cancelled) return;
        setUser(session.user);
        setExpiresAt(session.expiresAt);
      })
      .catch(() => {
        // 401 just means "not signed in yet".
      })
      .finally(() => {
        if (!cancelled) setLoading(false);
      });
    return () => {
      cancelled = true;
    };
  }, []);

  const login = useCallback(async (input: LoginInput) => {
    const session = await api.login(input);
    setUser(session.user);
    setExpiresAt(session.expiresAt);
  }, []);

  const register = useCallback(async (input: RegisterInput) => {
    const session = await api.register(input);
    setUser(session.user);
    setExpiresAt(session.expiresAt);
  }, []);

  const logout = useCallback(async () => {
    try {
      await api.logout();
    } finally {
      setUser(null);
      setExpiresAt(null);
    }
  }, []);

  const updateProfile = useCallback(async (patch: ProfilePatch) => {
    const result = await api.updateProfile(patch);
    setUser(result.user);
    return result.user;
  }, []);

  const value = useMemo<AuthContextValue>(
    () => ({ user, expiresAt, loading, login, register, logout, updateProfile }),
    [user, expiresAt, loading, login, register, logout, updateProfile],
  );

  return <AuthContext.Provider value={value}>{children}</AuthContext.Provider>;
}

export function useAuth(): AuthContextValue {
  const context = useContext(AuthContext);
  if (!context) throw new Error('useAuth must be used inside AuthProvider');
  return context;
}
