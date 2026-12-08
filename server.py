import errno
import hashlib
import json
import mimetypes
import os
import re
import secrets
import shutil
import socket
import stat
import subprocess
import sys
import tempfile
import threading
import urllib.request
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
INSTANCE_ID = hashlib.sha256(os.path.realpath(BASE_DIR).encode("utf-8")).hexdigest()[:12]
STATIC_DIR = os.path.join(BASE_DIR, "static")
META_FILE = os.path.join(BASE_DIR, "menu_meta.json")
BRIDGE_NAME = f"night_spice_bridge_{INSTANCE_ID}.exe" if os.name == "nt" else f"night_spice_bridge_{INSTANCE_ID}"
BRIDGE_EXE = os.path.join(tempfile.gettempdir(), BRIDGE_NAME)
BRIDGE_SOURCE = os.path.join(BASE_DIR, "c_bridge.c")
CORE_SOURCE = os.path.join(BASE_DIR, "Night_Spice.c")

HOST = os.environ.get("HOST", "0.0.0.0")
PORT = int(os.environ.get("PORT", "8000"))

BRIDGE_LOCK = threading.Lock()
ADMIN_SESSIONS = {}

MIME_OVERRIDES = {
    ".html": "text/html; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".js": "application/javascript; charset=utf-8",
    ".json": "application/json; charset=utf-8",
    ".svg": "image/svg+xml",
    ".png": "image/png",
    ".jpg": "image/jpeg",
    ".jpeg": "image/jpeg",
    ".ico": "image/x-icon",
}


def clean_line(val):
    return str(val or "").replace("\r", " ").replace("\n", " ").strip()


def load_menu_meta():
    if not os.path.isfile(META_FILE):
        return {"byName": {}, "byCategory": {}, "defaultImage": "/static/images/default-dish.svg"}
    try:
        with open(META_FILE, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return {"byName": {}, "byCategory": {}, "defaultImage": "/static/images/default-dish.svg"}


def get_lan_ip():
    """Return the host's primary LAN IPv4 address for cross-device access, if available."""
    for target in ("10.255.255.255", "8.8.8.8"):
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            sock.connect((target, 1))
            ip = sock.getsockname()[0]
            if ip and not ip.startswith("127."):
                return ip
        except OSError:
            pass
        finally:
            sock.close()
    try:
        ip = socket.gethostbyname(socket.gethostname())
        if ip and not ip.startswith("127."):
            return ip
    except OSError:
        pass
    return None


def ensure_executable(path):
    """Restore POSIX executable bits on copied binaries if stripped during transfer."""
    if os.name == "nt" or not os.path.isfile(path):
        return
    try:
        mode = os.stat(path).st_mode
        if not (mode & stat.S_IXUSR):
            os.chmod(path, mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    except OSError:
        pass


def compile_bridge():
    """Compile c_bridge.c for the current OS/architecture using an available C compiler."""
    if not os.path.isfile(BRIDGE_SOURCE):
        return False, "c_bridge.c not found in project folder."
    for compiler in ("cc", "gcc", "clang"):
        compiler_path = shutil.which(compiler)
        if not compiler_path:
            continue
        commands = []
        if sys.platform == "darwin":
            commands.append([
                compiler_path, "-O2", "-Wall", "-arch", "arm64", "-arch", "x86_64",
                BRIDGE_SOURCE, "-o", BRIDGE_EXE,
            ])
        commands.append([compiler_path, "-O2", "-Wall", BRIDGE_SOURCE, "-o", BRIDGE_EXE])
        for cmd in commands:
            try:
                res = subprocess.run(cmd, cwd=BASE_DIR, capture_output=True, text=True, timeout=30)
                if res.returncode == 0 and os.path.isfile(BRIDGE_EXE):
                    ensure_executable(BRIDGE_EXE)
                    return True, ""
            except (OSError, subprocess.SubprocessError):
                pass
    return False, f"{BRIDGE_NAME} is missing or incompatible, and no working C compiler was found."


def ensure_bridge():
    if os.path.isfile(BRIDGE_EXE):
        src_mtime = max(
            os.path.getmtime(p) for p in (BRIDGE_SOURCE, CORE_SOURCE) if os.path.isfile(p)
        )
        if os.path.getmtime(BRIDGE_EXE) >= src_mtime:
            ensure_executable(BRIDGE_EXE)
            return True, ""
    return compile_bridge()


def run_bridge(args, stdin_text=""):
    with BRIDGE_LOCK:
        ok, err_msg = ensure_bridge()
        if not ok:
            return 500, {"error": err_msg}
        proc = None
        for attempt in range(2):
            try:
                proc = subprocess.run(
                    [BRIDGE_EXE, *args],
                    input=stdin_text,
                    text=True,
                    capture_output=True,
                    cwd=BASE_DIR,
                    timeout=15,
                )
                break
            except OSError as exc:
                # Rebuild once if a copied binary belongs to another OS/CPU architecture.
                if attempt == 0:
                    rebuilt, rebuild_err = compile_bridge()
                    if rebuilt:
                        continue
                    return 500, {"error": f"Failed to run C backend ({BRIDGE_NAME}): {exc}. {rebuild_err}"}
                return 500, {"error": f"Failed to run C backend ({BRIDGE_NAME}): {exc}"}
            except subprocess.SubprocessError as exc:
                return 500, {"error": f"Failed to run C backend ({BRIDGE_NAME}): {exc}"}

    raw = (proc.stdout or "").strip()
    if not raw:
        err_msg = (proc.stderr or "").strip() or "Empty response from C backend."
        return 500, {"error": err_msg}

    try:
        data = json.loads(raw)
    except json.JSONDecodeError:
        return 500, {"error": f"Invalid JSON from C backend: {raw[:200]}"}

    if isinstance(data, dict) and "error" in data:
        status = int(data.get("status", 400))
        return status, {"error": data["error"]}

    return 200, data


def enrich_menu_items(items):
    meta = load_menu_meta()
    by_name = meta.get("byName", {})
    by_cat = meta.get("byCategory", {})
    default_img = meta.get("defaultImage", "/static/images/default-dish.svg")

    enriched = []
    for item in items:
        name = item.get("name", "")
        cat = item.get("category", "")
        name_meta = by_name.get(name, {})
        image = name_meta.get("image") or by_cat.get(cat) or default_img
        desc = name_meta.get("description") or f"Freshly prepared {cat.lower()} dish."
        enriched.append({
            **item,
            "image": image,
            "description": desc,
        })
    return enriched


class NightSpicesHandler(BaseHTTPRequestHandler):
    server_version = "NightSpicesServer/1.0"

    def log_message(self, fmt, *args):
        try:
            sys.stdout.write(f"[{self.log_date_time_string()}] {fmt % args}\n")
            sys.stdout.flush()
        except OSError:
            pass

    def send_json(self, status_code, payload):
        body = json.dumps(payload).encode("utf-8")
        self.send_response(status_code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def read_json_body(self):
        length = int(self.headers.get("Content-Length", "0") or "0")
        if length <= 0:
            return {}
        raw = self.rfile.read(length).decode("utf-8", errors="replace")
        try:
            data = json.loads(raw)
            return data if isinstance(data, dict) else {}
        except json.JSONDecodeError:
            return None

    def require_admin(self):
        auth = self.headers.get("Authorization", "")
        if not auth.startswith("Bearer "):
            self.send_json(401, {"error": "Admin login required."})
            return None
        token = auth[7:].strip()
        admin = ADMIN_SESSIONS.get(token)
        if not admin:
            self.send_json(401, {"error": "Session expired. Please log in again."})
            return None
        return admin

    def serve_static(self, rel_path):
        rel_path = rel_path.lstrip("/")
        target = os.path.abspath(os.path.join(STATIC_DIR, rel_path))
        static_root = os.path.abspath(STATIC_DIR)
        if not (target == static_root or target.startswith(static_root + os.sep)):
            self.send_json(403, {"error": "Forbidden"})
            return
        if not os.path.isfile(target):
            self.send_json(404, {"error": "File not found"})
            return

        ext = os.path.splitext(target)[1].lower()
        ctype = MIME_OVERRIDES.get(ext) or mimetypes.guess_type(target)[0] or "application/octet-stream"
        with open(target, "rb") as f:
            data = f.read()
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("X-NightSpices-Instance", INSTANCE_ID)
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        parsed = urlparse(self.path)
        path = parsed.path
        qs = parse_qs(parsed.query)

        if path == "/" or path == "/index.html":
            self.serve_static("index.html")
            return
        if path.startswith("/static/"):
            self.serve_static(path[len("/static/"):])
            return

        if path == "/api/menu":
            status, data = run_bridge(["menu"])
            if status != 200:
                self.send_json(status, data)
                return

            all_items = enrich_menu_items(data.get("items", []))
            categories = sorted({it.get("category", "") for it in all_items if it.get("category")})

            q = (qs.get("q", [""])[0] or "").strip().lower()
            cat = (qs.get("category", [""])[0] or "").strip()
            sort_mode = (qs.get("sort", ["default"])[0] or "default").strip()

            filtered = all_items
            if cat and cat.lower() != "all":
                filtered = [it for it in filtered if it.get("category", "").lower() == cat.lower()]
            if q:
                filtered = [
                    it for it in filtered
                    if q in it.get("name", "").lower() or q in it.get("category", "").lower()
                ]

            if sort_mode == "price_asc":
                filtered.sort(key=lambda it: (float(it.get("price", 0)), int(it.get("id", 0))))
            elif sort_mode == "price_desc":
                filtered.sort(key=lambda it: (-float(it.get("price", 0)), int(it.get("id", 0))))

            self.send_json(200, {"items": filtered, "categories": categories})
            return

        if path == "/api/orders/track":
            oid = clean_line(qs.get("id", [""])[0])
            phone = clean_line(qs.get("phone", [""])[0])
            status, data = run_bridge(["track-order"], f"{oid}\n{phone}\n")
            self.send_json(status, data)
            return

        if path == "/api/orders/history":
            phone = clean_line(qs.get("phone", [""])[0])
            status, data = run_bridge(["history"], f"{phone}\n")
            self.send_json(status, data)
            return

        if path == "/api/admin/overview":
            admin = self.require_admin()
            if not admin:
                return
            status, data = run_bridge(["admin-overview"])
            if status == 200 and isinstance(data, dict):
                data["admin"] = admin
            self.send_json(status, data)
            return

        self.send_json(404, {"error": "Endpoint not found"})

    def do_POST(self):
        path = urlparse(self.path).path
        body = self.read_json_body()
        if body is None:
            self.send_json(400, {"error": "Invalid JSON request body."})
            return

        if path == "/api/orders":
            name = clean_line(body.get("name"))
            phone = clean_line(body.get("phone"))
            address = clean_line(body.get("address"))
            email = clean_line(body.get("email"))
            items = body.get("items") or []
            if not isinstance(items, list):
                self.send_json(400, {"error": "Invalid items list."})
                return

            lines = [name, phone, address, email, str(len(items))]
            for it in items:
                if not isinstance(it, dict):
                    self.send_json(400, {"error": "Invalid cart item."})
                    return
                lines.append(f"{it.get('foodId', 0)} {it.get('quantity', 0)}")
            stdin_text = "\n".join(lines) + "\n"
            status, data = run_bridge(["place-order"], stdin_text)
            self.send_json(status, data)
            return

        m_cancel = re.fullmatch(r"/api/orders/(\d+)/cancel", path)
        if m_cancel:
            oid = m_cancel.group(1)
            phone = clean_line(body.get("phone"))
            status, data = run_bridge(["cancel-order"], f"{oid}\n{phone}\n")
            self.send_json(status, data)
            return

        if path == "/api/admin/login":
            username = clean_line(body.get("username"))
            password = clean_line(body.get("password"))
            status, data = run_bridge(["admin-login"], f"{username}\n{password}\n")
            if status == 200 and data.get("ok"):
                token = secrets.token_urlsafe(24)
                ADMIN_SESSIONS[token] = data.get("admin", username)
                self.send_json(200, {"ok": True, "admin": ADMIN_SESSIONS[token], "token": token})
            else:
                self.send_json(status, data)
            return

        if path == "/api/admin/logout":
            auth = self.headers.get("Authorization", "")
            if auth.startswith("Bearer "):
                ADMIN_SESSIONS.pop(auth[7:].strip(), None)
            self.send_json(200, {"ok": True})
            return

        if path == "/api/admin/menu":
            if not self.require_admin():
                return
            name = clean_line(body.get("name"))
            cat = clean_line(body.get("category"))
            price = body.get("price", "")
            status, data = run_bridge(["admin-add-food"], f"{name}\n{cat}\n{price}\n")
            self.send_json(status, data)
            return

        if path == "/api/admin/menu/sort":
            if not self.require_admin():
                return
            status, data = run_bridge(["admin-sort-menu"])
            self.send_json(status, data)
            return

        self.send_json(404, {"error": "Endpoint not found"})

    def do_PATCH(self):
        path = urlparse(self.path).path
        body = self.read_json_body()
        if body is None:
            self.send_json(400, {"error": "Invalid JSON request body."})
            return

        m_food = re.fullmatch(r"/api/admin/menu/(\d+)", path)
        if m_food:
            if not self.require_admin():
                return
            fid = m_food.group(1)
            has_price = 1 if ("price" in body and body["price"] is not None) else 0
            price_val = body.get("price", 0) if has_price else 0
            has_avail = 1 if ("available" in body and body["available"] is not None) else 0
            avail_val = (1 if body.get("available") else 0) if has_avail else 1
            stdin_text = f"{fid}\n{has_price}\n{price_val}\n{has_avail}\n{avail_val}\n"
            status, data = run_bridge(["admin-update-food"], stdin_text)
            self.send_json(status, data)
            return

        m_ord = re.fullmatch(r"/api/admin/orders/(\d+)/status", path)
        if m_ord:
            if not self.require_admin():
                return
            oid = m_ord.group(1)
            new_status = clean_line(body.get("status"))
            status, data = run_bridge(["admin-order-status"], f"{oid}\n{new_status}\n")
            self.send_json(status, data)
            return

        self.send_json(404, {"error": "Endpoint not found"})

    def do_DELETE(self):
        path = urlparse(self.path).path
        m_food = re.fullmatch(r"/api/admin/menu/(\d+)", path)
        if m_food:
            if not self.require_admin():
                return
            fid = m_food.group(1)
            status, data = run_bridge(["admin-remove-food"], f"{fid}\n")
            self.send_json(status, data)
            return

        self.send_json(404, {"error": "Endpoint not found"})


def is_night_spices_running(port):
    """Return True if an existing Night Spices server is already responding on localhost:port."""
    try:
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        with opener.open(f"http://127.0.0.1:{port}/", timeout=1.5) as resp:
            return (
                resp.headers.get("Server", "").startswith("NightSpicesServer")
                and resp.headers.get("X-NightSpices-Instance") == INSTANCE_ID
            )
    except Exception:
        return False


def print_server_urls(port):
    local_host = "127.0.0.1" if HOST in ("0.0.0.0", "", "::") else HOST
    local_url = f"http://{local_host}:{port}"
    print(f"  This device:   {local_url}")
    if HOST in ("0.0.0.0", "", "::"):
        lan_ip = get_lan_ip()
        if lan_ip:
            print(f"  Other devices: http://{lan_ip}:{port}  (Mac / Windows / Mobile on same Wi-Fi/LAN)")
    return local_url


class NightSpicesServer(ThreadingHTTPServer):
    allow_reuse_address = os.name != "nt"


def main():
    if "--cli" in sys.argv[1:]:
        ok, err_msg = ensure_bridge()
        if not ok:
            print(err_msg, file=sys.stderr)
            sys.exit(1)
        try:
            res = subprocess.run([BRIDGE_EXE, "--cli"], cwd=BASE_DIR)
            sys.exit(res.returncode)
        except OSError as exc:
            rebuilt, rebuild_err = compile_bridge()
            if rebuilt:
                sys.exit(subprocess.run([BRIDGE_EXE, "--cli"], cwd=BASE_DIR).returncode)
            print(f"Failed to launch C CLI: {exc}. {rebuild_err}", file=sys.stderr)
            sys.exit(1)

    ensure_bridge()
    port_from_env = "PORT" in os.environ
    chosen_port = PORT
    server = None

    try:
        server = NightSpicesServer((HOST, chosen_port), NightSpicesHandler)
    except OSError as exc:
        if exc.errno in (errno.EADDRINUSE, 48, 98, 10048):
            if is_night_spices_running(chosen_port):
                print(f"Night Spices website is ALREADY running on port {chosen_port}:")
                local_url = print_server_urls(chosen_port)
                print("To restart it, stop the existing server process first.")
                if os.environ.get("NO_BROWSER") != "1":
                    webbrowser.open(local_url)
                return
            if not port_from_env:
                for candidate in range(chosen_port + 1, chosen_port + 21):
                    try:
                        server = NightSpicesServer((HOST, candidate), NightSpicesHandler)
                        chosen_port = candidate
                        break
                    except OSError:
                        continue
        if server is None:
            print(f"Could not start server on {HOST}:{chosen_port}: {exc}")
            sys.exit(1)

    print("Night Spices website is running:")
    local_url = print_server_urls(chosen_port)
    print("Press Ctrl+C in this window to stop the server.")
    if os.environ.get("NO_BROWSER") != "1":
        threading.Timer(0.6, lambda: webbrowser.open(local_url)).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nServer stopped.")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
