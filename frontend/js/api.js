// frontend/js/api.js
// The only place that talks to the C++ server. Every call:
//   * sends/receives JSON (the server requires Content-Type: application/json)
//   * sends the HttpOnly session cookie automatically (credentials: same-origin)
//   * turns error responses into an ApiError with the server's message
//   * sends the user to the login page when the session has expired (401)

export class ApiError extends Error {
  constructor(status, code, message) {
    super(message);
    this.status = status;
    this.code = code;
  }
}

const LOGIN_PAGE = "/pages/login.html";
const DEFAULT_PAGE = "/pages/dashboard.html";

async function request(method, path, body, { redirectOn401 = true } = {}) {
  const options = {
    method,
    headers: { Accept: "application/json" },
    credentials: "same-origin",
  };
  if (body !== undefined) {
    options.headers["Content-Type"] = "application/json";
    options.body = JSON.stringify(body);
  }

  let response;
  try {
    response = await fetch(path, options);
  } catch {
    throw new ApiError(0, "NETWORK", "Cannot reach the server. Is it running?");
  }
  const data = await response.json().catch(() => ({}));

  if (response.status === 401 && redirectOn401) {
    redirectToLogin();
  }
  if (!response.ok) {
    throw new ApiError(response.status, data?.error?.code ?? "ERROR",
                       data?.error?.message ?? `Request failed (${response.status})`);
  }
  return data;
}

export const api = {
  get: (path, options) => request("GET", path, undefined, options),
  post: (path, body = {}, options) => request("POST", path, body, options),
  put: (path, body = {}, options) => request("PUT", path, body, options),
  del: (path, options) => request("DELETE", path, undefined, options),
};

export function redirectToLogin() {
  const next = location.pathname + location.search;
  location.href = `${LOGIN_PAGE}?next=${encodeURIComponent(next)}`;
}

// Only allow redirects to our own pages, never to another website
// ("open redirect" protection).
export function safeNextPage(candidate) {
  return /^\/pages\/[a-z-]+\.html(\?[\w=&%.-]*)?$/.test(candidate ?? "") ? candidate : DEFAULT_PAGE;
}
