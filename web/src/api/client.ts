// Typed client for the v0blox C++ backend API.
// Successful responses: plain JSON objects. Errors: { error: { code, message, fields? } }.

export interface User {
  id: number;
  username: string;
  displayName: string;
  bio: string;
  avatarColor: string;
  role: string;
  createdAt: string;
}

export interface SessionResponse {
  user: User;
  expiresAt: string;
}

export interface RegisterInput {
  username: string;
  email: string;
  password: string;
  displayName?: string;
}

export interface LoginInput {
  login: string;
  password: string;
}

export interface ProfilePatch {
  displayName?: string;
  bio?: string;
  avatarColor?: string;
}

export class ApiError extends Error {
  status: number;
  code: string;
  fields: Record<string, string>;

  constructor(status: number, code: string, message: string, fields: Record<string, string> = {}) {
    super(message);
    this.name = 'ApiError';
    this.status = status;
    this.code = code;
    this.fields = fields;
  }
}

async function request<T>(path: string, init: RequestInit = {}): Promise<T> {
  let response: Response;
  try {
    response = await fetch(path, {
      credentials: 'same-origin',
      ...init,
      headers: {
        Accept: 'application/json',
        ...(init.body ? { 'Content-Type': 'application/json' } : {}),
        ...(init.headers ?? {}),
      },
    });
  } catch {
    throw new ApiError(0, 'network_error', 'Cannot reach the v0blox server. Check your connection and try again.');
  }

  if (response.status === 204) return undefined as T;

  let payload: unknown = null;
  const text = await response.text();
  if (text) {
    try {
      payload = JSON.parse(text);
    } catch {
      payload = null;
    }
  }

  if (!response.ok) {
    const error = (payload as { error?: { code?: string; message?: string; fields?: Record<string, string> } } | null)?.error;
    throw new ApiError(
      response.status,
      error?.code ?? 'unknown_error',
      error?.message ?? `Request failed (${response.status}).`,
      error?.fields ?? {},
    );
  }
  return payload as T;
}

export const api = {
  session: () => request<SessionResponse>('/api/v1/auth/session'),
  register: (input: RegisterInput) =>
    request<SessionResponse>('/api/v1/auth/register', { method: 'POST', body: JSON.stringify(input) }),
  login: (input: LoginInput) =>
    request<SessionResponse>('/api/v1/auth/login', { method: 'POST', body: JSON.stringify(input) }),
  logout: () => request<void>('/api/v1/auth/logout', { method: 'POST', body: '{}' }),
  updateProfile: (patch: ProfilePatch) =>
    request<{ user: User }>('/api/v1/users/me', { method: 'PATCH', body: JSON.stringify(patch) }),
};
