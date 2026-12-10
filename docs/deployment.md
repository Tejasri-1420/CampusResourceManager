# Deployment guide

Campus Resource Manager is **one program**: `crm_server` answers the REST API
*and* serves the website (HTML/CSS/JS) from the same address. So "deploying
the frontend and the backend" means running that one program somewhere, with
three things set up:

| Concern | How it is handled |
|---|---|
| **Program** | an optimised Release build: a single executable |
| **Database persistence** | SQLite file in a `data/` folder (Windows) or a Docker **volume** (`/app/data`) that outlives the program |
| **Secrets** | environment variables from a `server.env` / `.env` file that is never committed (`.gitignore`, `.dockerignore`) |

All settings are environment variables read by the C++ `AppConfig` class:

| Variable | Default | Meaning |
|---|---|---|
| `CRM_PORT` | `8080` | HTTP port |
| `CRM_THREADS` | `4` | request worker threads (1-64) |
| `CRM_DB_PATH` | `data/campus.db` | SQLite database file (folder is created) |
| `CRM_FRONTEND_DIR` | `frontend` | website files |
| `CRM_SCRIPTS_DIR` | `database` | `schema.sql` / `seed.sql` |
| `CRM_LOG_DIR` | `data/logs` | exported reports go to its sibling `data/reports` |
| `CRM_ADMIN_EMAIL` + `CRM_ADMIN_PASSWORD` | – | create the first admin on start (only if that email doesn't exist yet) |
| `CRM_SECURE_COOKIES` | `0` | `1` = login cookie only over HTTPS. **Turn on behind HTTPS** |
| `CRM_SESSION_HOURS` | `8` | how long a login lasts (1-168) |
| `CRM_SEED_DEMO` + `CRM_DEMO_PASSWORD` | off | demo data for a new database. **Never in production** |

The template with explanations is [`.env.example`](../.env.example).

---

## Option A: Windows release bundle (tested)

No compiler is needed on the target PC: the `.exe` is statically linked.

**1. Build the bundle** (on the development PC):

```powershell
.\scripts\package-windows.ps1
```

This creates `dist\CampusResourceManager-1.0.0-windows-x64.zip` (about 2.3 MB).

**2. On the target PC**, unzip it, then:

```powershell
Copy-Item server.env.example server.env
notepad server.env        # set CRM_ADMIN_EMAIL and a strong CRM_ADMIN_PASSWORD
.\start-server.ps1        # or double-click start-server.cmd
```

Open `http://localhost:8080` and log in as that admin, then create the other
accounts on the **Users** page. After the first start you can delete the
two `CRM_ADMIN_*` lines: the account is stored in the database.

To let other computers on the campus network use it, allow the port in
Windows Firewall (run PowerShell as administrator) and share
`http://<this-pc's-ip>:8080`:

```powershell
New-NetFirewallRule -DisplayName "Campus Resource Manager" -Direction Inbound -Protocol TCP -LocalPort 8080 -Action Allow
```

**Backup**: stop the server (Ctrl+C) and copy the `data\` folder.
**Upgrade**: unzip the new version into a new folder and move `data\` and
`server.env` across.

---

## Option B: Docker (Linux server or any cloud host)

Docker packages the program and everything it needs into an **image**. A
running copy of an image is a **container**. Containers are disposable, so
the database lives in a **volume**: storage that Docker keeps when a
container is removed or replaced.

The `Dockerfile` builds the server on Ubuntu 24.04 with GCC in a first stage,
then copies only the program, the website and the SQL scripts into a small
runtime image that runs as a non-root user.

```bash
cp .env.example .env          # then set CRM_ADMIN_EMAIL / CRM_ADMIN_PASSWORD
docker compose up -d --build  # build the image and start it in the background
docker compose logs -f        # watch the log (Ctrl+C stops watching, not the app)
```

Open `http://<server>:8080`.

| Task | Command |
|---|---|
| Stop / start | `docker compose stop` / `docker compose start` |
| Upgrade to new code | `git pull && docker compose up -d --build` (the volume keeps the data) |
| Backup the database | `docker compose stop && docker run --rm -v campusresourcemanager_crm-data:/data -v "$PWD":/backup ubuntu tar czf /backup/crm-data.tgz -C /data . && docker compose start` |
| Health check URL | `GET /api/health` (returns `{"status":"ok"}`) |

**Verified automatically:** the GitHub Actions workflow
(`.github/workflows/ci.yml`) builds this image on every push and runs a smoke
test. It starts a container with the admin from environment variables,
logs in, creates a lab, then **replaces the container** using the same
volume and checks that the lab is still there. Docker was not installed on
the development PC, so this CI run is how the Docker setup is tested.

### HTTPS

Put a reverse proxy in front of the app for HTTPS, e.g. **Caddy**, which gets
a free Let's Encrypt certificate automatically. With a domain pointing at the
server, a `Caddyfile` of

```
labops.your-college.edu {
    reverse_proxy localhost:8080
}
```

is enough. Then set `CRM_SECURE_COOKIES=1` in `.env` and restart.

### Cloud hosting

Any host that runs a Dockerfile and offers a **persistent disk** works: a
college server or VPS, or a platform-as-a-service. Mount the persistent
disk at `/app/data` and set the variables from `.env.example` in the
host's secret settings. Without a persistent disk, every redeploy would
start with an empty database.

---

## Production checklist

- [ ] `CRM_SEED_DEMO` is **not** set (no demo accounts with known passwords)
- [ ] The first admin has a strong password; `server.env` / `.env` is not in git
- [ ] HTTPS in front of the app, and `CRM_SECURE_COOKIES=1`
- [ ] `data/` (or the Docker volume) is on persistent storage and backed up
- [ ] Firewall exposes only the HTTPS port (443), not 8080 directly
