# worynim@gmail.com
"""
@file claude_login.py
@brief 트레이 메뉴 "Claude 로그인" — 새 터미널 창에서 `claude auth login` 을 실행한다
@details 사용량 직접 조회([usage] poll)에 쓰는 토큰은 터미널 Claude Code 로그인이 만든다.
         로그인은 브라우저에서 하고, 이 모듈은 명령을 띄우기만 한다 (토큰·비밀번호를 다루지 않음).
         - macOS: Terminal.app (osascript) · Windows: 새 콘솔 (cmd /k) · Linux: x-terminal-emulator 등
         - 앱을 Finder·시작 메뉴로 띄우면 PATH 가 짧아 claude 를 못 찾을 수 있어 흔한 설치 위치도 본다.
"""
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

LOGIN_ARGS = ["auth", "login"]
LINUX_TERMINALS = (("x-terminal-emulator", "-e"), ("gnome-terminal", "--"), ("konsole", "-e"), ("xterm", "-e"))


def candidates(home: Path, platform: str) -> list:
    """PATH 에 없을 때 찾아볼 claude 설치 위치"""
    if platform == "win32":
        appdata = Path(os.environ.get("APPDATA", home / "AppData" / "Roaming"))
        return [home / ".local" / "bin" / "claude.exe", appdata / "npm" / "claude.cmd"]
    return [home / ".local" / "bin" / "claude", home / ".claude" / "local" / "claude",
            Path("/opt/homebrew/bin/claude"), Path("/usr/local/bin/claude")]


def find_claude(which=shutil.which, home=None, platform=None, exists=os.path.isfile):
    """claude 실행 파일 경로. 없으면 None."""
    found = which("claude")
    if found:
        return found
    for p in candidates(home or Path.home(), platform or sys.platform):
        if exists(str(p)):
            return str(p)
    return None


def _applescript_str(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def launch_command(claude: str, platform: str, which=shutil.which):
    """(실행할 명령, Popen 추가 인자). 쓸 터미널이 없으면 None."""
    if platform == "darwin":
        line = shlex.join([claude, *LOGIN_ARGS])
        script = f"tell application \"Terminal\"\nactivate\ndo script {_applescript_str(line)}\nend tell"
        return ["osascript", "-e", script], {}
    if platform == "win32":
        return ["cmd", "/k", claude, *LOGIN_ARGS], {"creationflags": getattr(subprocess, "CREATE_NEW_CONSOLE", 0)}
    for term, flag in LINUX_TERMINALS:
        if which(term):
            return [term, flag, claude, *LOGIN_ARGS], {}
    return None


def open_login(popen=subprocess.Popen, which=shutil.which, platform=None, home=None, exists=os.path.isfile) -> str:
    """새 터미널에서 Claude 로그인을 띄우고 메뉴에 보여 줄 문구를 돌려준다."""
    platform = platform or sys.platform
    claude = find_claude(which, home, platform, exists)
    if not claude:
        return "claude 명령을 찾을 수 없습니다 — Claude Code 를 먼저 설치하세요"
    cmd = launch_command(claude, platform, which)
    if cmd is None:
        return "터미널 프로그램을 찾을 수 없습니다 — 터미널에서 claude auth login 을 실행하세요"
    args, extra = cmd
    try:
        popen(args, **extra)
    except OSError as e:
        return f"Claude 로그인 창을 열지 못했습니다: {e}"
    return "터미널에서 로그인을 진행하세요 (브라우저가 열립니다)"
