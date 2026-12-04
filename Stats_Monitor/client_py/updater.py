"""
@file updater.py
@brief PC 클라이언트 자동 업데이트 — 웹 플래셔에 올라온 최신 버전을 확인해 더 높으면 받아 바꾸고 다시 시작한다.
@details
  1. 웹 플래셔의 `firmware/clients.json`(웹 플래셔 다운로드 목록과 같은 파일)에서 이 프로젝트 버전을 읽는다.
  2. 실행 중인 버전보다 높고 이 플랫폼(macos-arm64 · windows-x64) 빌드가 있으면
     GitHub Release 의 실행 파일을 받는다 (태그·파일명 규칙은 build-clients.yml · web/src/config.ts 와 같다).
     GitHub API 가 알려 주는 SHA-256 이 있으면 대조하고, 다르면 버린다.
  3. 실행 파일을 바꿔 놓는다.
     - macOS: 새 .app 을 같은 폴더에 풀고 옛 .app 과 자리를 바꾼다 (옛것은 다시 시작한 뒤 지움).
     - Windows: 실행 중인 .exe 는 지울 수 없지만 이름은 바꿀 수 있어 `.exe.old` 로 옮기고 새 .exe 를 넣는다
       (`.old` 는 다음 실행 때 지움).
  4. 지금 프로세스가 끝나기를 기다렸다가 새 앱을 여는 작은 스크립트를 띄우고, 호출한 쪽(트레이)이 종료한다.
  PyInstaller 로 빌드한 실행 파일(sys.frozen)에서만 바꾼다. 소스로 실행 중이면 새 버전이 있다고 알리기만 한다.
  어느 단계든 실패하면 지금 버전을 그대로 쓰고, 다음 확인 때 다시 시도한다.
  같은 파일을 PC 앱마다 복사해 쓴다 (Agent_Monitor/bridge_py · Stats_Monitor/client_py · Screen_To_OLEDs).
  고칠 때는 세 곳을 함께 — Agent_Monitor 테스트(test_updater.py)가 세 파일이 같은지 확인한다.
"""
import hashlib
import json
import os
import platform
import shutil
import ssl
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request
import zipfile
from pathlib import Path

FEED_URL = "https://worynim.github.io/DeskStream/firmware/clients.json"
REPOSITORY = "worynim/DeskStream"
TIMEOUT_SEC = 20
FIRST_CHECK_SEC = 5                  # 앱을 켜고 이만큼 뒤에 첫 확인
CHECK_EVERY_SEC = 24 * 3600          # 그다음은 하루에 한 번
STAGING_PREFIX = ".update-"          # macOS: .app 옆에 만드는 임시 폴더 이름 앞부분
OLD_SUFFIX = ".old"                  # Windows: 바꿔 놓은 옛 .exe 뒤에 붙는 이름
MIN_SIZE = 1_000_000                 # 이보다 작으면 실행 파일이 아니라고 본다 (오류 페이지 등)


class UpdateError(Exception):
    pass


def parse_version(text: str) -> tuple:
    """'0.8.4' → (0, 8, 4). 숫자가 아닌 조각이 있으면 ValueError."""
    return tuple(int(part) for part in str(text).strip().lstrip("v").split("."))


def is_newer(remote: str, local: str) -> bool:
    try:
        return parse_version(remote) > parse_version(local)
    except ValueError:
        return False


def platform_id(system: str = sys.platform, machine: str = None):
    """웹 플래셔 clients.json 의 플랫폼 이름. 빌드가 없는 플랫폼이면 None."""
    machine = (machine or platform.machine()).lower()
    if system == "darwin" and machine in ("arm64", "aarch64"):
        return "macos-arm64"
    if system == "win32" and machine in ("amd64", "x86_64"):
        return "windows-x64"
    return None


def asset_name(project: str, app: str, version: str, plat: str) -> tuple:
    """(릴리스 태그, 파일 이름, 다운로드 URL) — build-clients.yml · web/src/config.ts 의 규칙과 같다."""
    tag = f"{project}-client-v{version}"
    ext = "zip" if plat.startswith("macos") else "exe"
    name = f"{app}-{version}-{plat}.{ext}"
    url = f"https://github.com/{REPOSITORY}/releases/download/{tag}/{name}"
    return tag, name, url


def latest_from_feed(data: dict, project: str, plat: str):
    """clients.json 에서 이 프로젝트의 버전. 형식이 다르거나 이 플랫폼 빌드가 없으면 None."""
    if not isinstance(data, dict) or data.get("schemaVersion") != 1:
        return None
    for client in data.get("clients", []):
        if isinstance(client, dict) and client.get("project") == project:
            if plat in client.get("platforms", []) and isinstance(client.get("version"), str):
                return client["version"]
    return None


def install_target(executable: str = None, system: str = sys.platform) -> Path:
    """바꿔 놓을 대상: macOS 는 .app 묶음, Windows 는 .exe 파일."""
    exe = Path(executable or sys.executable).resolve()
    if system == "darwin":
        app = exe.parents[2]                                  # X.app/Contents/MacOS/X
        if app.suffix != ".app" or exe.parent.name != "MacOS":
            raise UpdateError(f".app 안에서 실행 중이 아닙니다: {exe}")
        return app
    return exe


def _ssl_context():
    try:
        import certifi
        return ssl.create_default_context(cafile=certifi.where())
    except ImportError:
        return ssl.create_default_context()


def _open(url: str, accept: str = "*/*"):
    req = urllib.request.Request(url, headers={"User-Agent": "DeskStream-updater", "Accept": accept})
    return urllib.request.urlopen(req, timeout=TIMEOUT_SEC, context=_ssl_context())


def http_json(url: str, accept: str = "application/json"):
    with _open(url, accept) as resp:
        return json.loads(resp.read().decode("utf-8"))


def release_digest(tag: str, name: str, fetch_json=http_json):
    """GitHub API 가 알려 주는 파일 SHA-256 (없거나 조회 실패면 None — 그때는 HTTPS 다운로드만 믿는다)."""
    try:
        rel = fetch_json(f"https://api.github.com/repos/{REPOSITORY}/releases/tags/{tag}",
                         "application/vnd.github+json")
    except Exception:
        return None
    for asset in rel.get("assets", []) if isinstance(rel, dict) else []:
        digest = asset.get("digest") or ""
        if asset.get("name") == name and digest.startswith("sha256:"):
            return digest.split(":", 1)[1].lower()
    return None


def download(url: str, dest: Path, opener=_open) -> str:
    """dest 에 받고 SHA-256 을 돌려준다."""
    h = hashlib.sha256()
    with opener(url) as resp, open(dest, "wb") as f:
        while chunk := resp.read(1 << 16):
            h.update(chunk)
            f.write(chunk)
    return h.hexdigest()


# ── 설치 (실행 파일 바꾸기) ─────────────────────────────────────────────

def cleanup_leftovers(target: Path):
    """지난 업데이트가 남긴 것(macOS 임시 폴더 · Windows .old)을 지운다. 실패해도 무시."""
    try:
        if target.suffix == ".app":
            for p in target.parent.glob(f"{STAGING_PREFIX}{target.stem}-*"):
                shutil.rmtree(p, ignore_errors=True)
        else:
            old = target.with_name(target.name + OLD_SUFFIX)
            if old.exists():
                old.unlink()
    except OSError:
        pass


def install_macos(archive: Path, app: Path, unzip=None) -> Path:
    """zip 안의 새 .app 을 app 자리에 넣는다. 옛 .app 이 든 임시 폴더를 돌려준다 (다시 시작한 뒤 지울 것)."""
    staging = Path(tempfile.mkdtemp(prefix=f"{STAGING_PREFIX}{app.stem}-", dir=app.parent))
    try:
        if unzip:
            unzip(archive, staging / "new")
        else:   # ditto 로 풀어야 .app 의 심볼릭 링크·서명이 그대로 남는다 (빌드할 때 ditto 로 묶음)
            subprocess.run(["ditto", "-x", "-k", str(archive), str(staging / "new")], check=True,
                           capture_output=True, timeout=120)
            subprocess.run(["xattr", "-dr", "com.apple.quarantine", str(staging / "new")],
                           capture_output=True, timeout=30)
        new_app = staging / "new" / app.name
        if not (new_app / "Contents" / "MacOS" / app.stem).is_file():
            raise UpdateError(f"받은 파일에 {app.name} 이 없습니다")
        os.rename(app, staging / "old.app")
        try:
            os.rename(new_app, app)
        except OSError:
            os.rename(staging / "old.app", app)              # 되돌림
            raise
        return staging
    except Exception:
        if not (staging / "old.app").exists():
            shutil.rmtree(staging, ignore_errors=True)
        raise


def install_windows(new_exe: Path, exe: Path):
    """실행 중인 exe 를 .old 로 옮기고 새 exe 를 그 자리에 둔다."""
    with open(new_exe, "rb") as f:
        if f.read(2) != b"MZ":
            raise UpdateError("받은 파일이 Windows 실행 파일이 아닙니다")
    old = exe.with_name(exe.name + OLD_SUFFIX)
    if old.exists():
        old.unlink()
    os.replace(exe, old)
    try:
        shutil.move(str(new_exe), str(exe))
    except OSError:
        os.replace(old, exe)                                  # 되돌림
        raise


def relaunch_after_exit(target: Path, pid: int = None, cleanup: Path = None):
    """이 프로세스가 끝나면 새 앱을 여는 스크립트를 따로 띄운다 (훅 포트를 넘겨받으려면 먼저 끝나야 함)."""
    pid = pid or os.getpid()
    if sys.platform == "darwin":
        script = (f'while kill -0 {pid} 2>/dev/null; do sleep 0.5; done; '
                  + (f'rm -rf "{cleanup}"; ' if cleanup else "")
                  + f'open "{target}"')
        subprocess.Popen(["/bin/sh", "-c", script], start_new_session=True,
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    elif os.name == "nt":
        path = str(target).replace("'", "''")
        ps = (f"try {{ Wait-Process -Id {pid} -Timeout 60 -ErrorAction SilentlyContinue }} catch {{}}; "
              f"Start-Process -FilePath '{path}'")
        flags = 0x00000008 | 0x00000200 | 0x08000000   # DETACHED_PROCESS | NEW_PROCESS_GROUP | CREATE_NO_WINDOW
        subprocess.Popen(["powershell", "-NoProfile", "-WindowStyle", "Hidden", "-Command", ps],
                         creationflags=flags, close_fds=True)
    else:
        raise UpdateError("이 OS 는 자동 업데이트를 지원하지 않습니다")


class Updater:
    """한 번의 확인 → (있으면) 받기 → 바꿔 놓기. 상태 문구는 트레이 메뉴에 보여 준다."""

    def __init__(self, project: str, app: str, current: str, log=print, frozen: bool = None,
                 fetch_json=http_json, opener=_open, plat: str = None, target: Path = None, unzip=None):
        self.project, self.app, self.current = project, app, current
        self.log = log
        self.frozen = bool(getattr(sys, "frozen", False)) if frozen is None else frozen
        self.fetch_json, self.opener = fetch_json, opener
        self.plat = plat if plat is not None else platform_id()
        self.target, self.unzip = target, unzip
        self.status = ""                 # 트레이 메뉴 한 줄 ("" = 숨김)
        self.pending = None              # 설치를 마친 뒤 다시 시작할 (target, cleanup)

    def check(self):
        """새 버전이 있으면 그 버전 문자열, 없으면 None."""
        if not self.plat:
            return None
        latest = latest_from_feed(self.fetch_json(FEED_URL), self.project, self.plat)
        return latest if latest and is_newer(latest, self.current) else None

    def run_once(self) -> bool:
        """확인하고, 실행 파일이면 받아서 바꿔 놓는다. 다시 시작할 준비가 되면 True."""
        if self.pending:
            return True
        try:
            latest = self.check()
        except Exception as e:           # 오프라인 등 — 지금 버전을 그대로 쓰고 다음에 다시
            self.status = "업데이트 확인 실패 (인터넷 연결 확인)"
            self.log(f"[update] 최신 버전 확인 실패: {e}")
            return False
        if not latest:
            self.status = ""
            return False
        if not self.frozen:
            self.status = f"새 버전 v{latest} 있음 (소스 실행 — git pull)"
            self.log(f"[update] 새 버전 v{latest} 있음 — 소스로 실행 중이라 자동으로 바꾸지 않습니다")
            return False
        self.status = f"v{latest} 받는 중…"
        self.log(f"[update] v{self.current} → v{latest} 업데이트 시작")
        try:
            self.pending = self._install(latest)
        except Exception as e:
            self.status = f"업데이트 실패 (v{latest}): {e}"[:80]
            self.log(f"[update] 실패: {e}")
            return False
        self.status = f"v{latest} 설치됨 — 다시 시작합니다"
        self.log(f"[update] v{latest} 설치 완료")
        return True

    def _install(self, version: str):
        target = self.target or install_target()
        cleanup_leftovers(target)
        tag, name, url = asset_name(self.project, self.app, version, self.plat)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / name
            got = download(url, path, self.opener)
            want = release_digest(tag, name, self.fetch_json)
            if want and got != want:
                raise UpdateError("받은 파일의 SHA-256 이 릴리스와 다릅니다")
            if path.stat().st_size < MIN_SIZE:
                raise UpdateError("받은 파일이 너무 작습니다")
            if self.plat.startswith("macos"):
                if not zipfile.is_zipfile(path):
                    raise UpdateError("받은 파일이 zip 이 아닙니다")
                return target, install_macos(path, target, self.unzip)
            install_windows(path, target)
            return target, None

    def relaunch(self):
        target, cleanup = self.pending
        relaunch_after_exit(target, cleanup=cleanup)


def run_loop(updater: Updater, on_restart, can_restart=lambda: True, refresh=lambda: None,
             enabled=lambda: True, wake: threading.Event = None, log=print,
             first: float = FIRST_CHECK_SEC, every: float = CHECK_EVERY_SEC, poll: float = 2):
    """자동 업데이트 스레드 본체. 새 버전을 설치하면 can_restart() 가 참이 될 때까지 기다렸다가
    새 앱을 띄우는 스크립트를 걸고 on_restart()(앱 종료)를 부른다.
    wake 를 set 하면 바로 확인한다 (메뉴의 "업데이트 확인" — enabled() 가 거짓이어도 확인).
    refresh() 는 상태 문구가 바뀔 수 있을 때마다 부른다 (메뉴·화면 갱신)."""
    wake = wake or threading.Event()
    wake.wait(first)
    while True:
        manual = wake.is_set()
        wake.clear()
        try:
            want = manual or enabled()
        except Exception:
            want = True
        if want and updater.run_once():
            refresh()
            while not can_restart():
                time.sleep(poll)
            try:
                updater.relaunch()
            except Exception as e:
                updater.status = f"다시 시작 실패: {e} — 앱을 직접 다시 여세요"[:80]
                log(f"[update] {updater.status}")
                refresh()
                return
            on_restart()
            return
        if manual and not updater.status:
            updater.status = f"최신 버전입니다 (v{updater.current})"
        refresh()
        wake.wait(every)
