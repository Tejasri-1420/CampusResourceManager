// frontend/js/api.js
// One small wrapper around fetch() that every page uses to call the C++ API.
// It always returns parsed JSON, and throws an Error with the server's
// message when the response status is not 2xx.

export async function apiRequest(path, { method = "GET", body } = {}) {
  const options = {
    method,
    headers: { Accept: "application/json" },
    credentials: "same-origin", // send the session cookie (added in Phase 4)
  };
  if (body !== undefined) {
    options.headers["Content-Type"] = "application/json";
    options.body = JSON.stringify(body);
  }

  const response = await fetch(path, options);
  const data = await response.json().catch(() => ({}));

  if (!response.ok) {
    const message = data?.error?.message || `Request failed (${response.status})`;
    const error = new Error(message);
    error.status = response.status;
    throw error;
  }
  return data;
}
