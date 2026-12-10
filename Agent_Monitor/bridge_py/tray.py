# worynim@gmail.com
"""
@file tray.py
@brief 메뉴 막대(트레이) 아이콘으로 데몬 실행 — `python3 agent_bridge.py tray`
@details pystray + Pillow (Stats_Monitor 클라이언트와 같은 방식). 데몬(훅 서버·장치 연결)은 백그라운드 스레드,
         아이콘은 메인 스레드(macOS 요구사항)에서 돈다.
         아이콘 색: 회색 = 장치 없음 · 초록 = USB · 파랑 = BLE · 주황 = 승인 대기 중 · 빨강 = 시작 실패(포트 사용 중)
         메뉴: 앱 버전 · 상태(연결·세션 수·승인 대기·장치 키 없음·사용량 로그인 필요 안내) · 부저 소리(켜기/끄기 — 설정 파일 [device] mute)
               · 화면 자동 꺼짐(끄지 않음·5·10·30·60분 — 설정 파일 [device] screen_off) · 설정 파일 열기 · Claude Code 훅 설치/제거(결과는 메뉴 한 줄)
               · Claude 로그인(새 터미널에서 claude auth login — claude_login.py) · 업데이트 확인(진행·결과는 메뉴 한 줄) · 종료
         자동 업데이트: 시작 직후와 하루에 한 번 웹 플래셔의 최신 버전을 확인해, 더 높으면 받아서 바꾸고 다시 시작한다
                        (updater.py · 설정 파일 [update] auto = false 로 끔). 승인 대기 중이면 끝날 때까지 기다렸다가 다시 시작.
"""
import os
import subprocess
import sys
import threading
import time

import pystray
from PIL import Image, ImageDraw

import claude_login
import commands
import hooks_config
from updater import Updater
from version import VERSION

COLORS = {None: (140, 140, 140), "usb": (40, 170, 80), "ble": (40, 110, 220), "approve": (240, 140, 20),
          "error": (220, 50, 50)}
REFRESH_SEC = 2
PROJECT, APP_NAME = "Agent_Monitor", "AgentMonitor"   # clients.json 의 project · app (agent_monitor.spec APP_NAME)
UPDATE_FIRST_SEC = 5               # 시작하고 이만큼 뒤에 첫 확인 (트레이가 뜬 다음)
UPDATE_EVERY_SEC = 24 * 3600       # 그다음은 하루에 한 번


def make_icon(color) -> Image.Image:
    img = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for k in range(4):                     # OLED 4장을 닮은 막대 4개
        d.rectangle((4 + k * 15, 18, 15 + k * 15, 46), fill=color)
    return img


def open_file(path):
    """설정 파일을 기본 편집기로 연다 (없으면 예시로 만든다)."""
    commands.ensure_config(path)
    if sys.platform == "darwin":
        subprocess.run(["open", "-t", str(path)])
    elif os.name == "nt":
        os.startfile(str(path))            # noqa: S606 — 사용자 자신의 설정 파일
    else:
        subprocess.run(["xdg-open", str(path)])


def status_text(bridge) -> str:
    kind = bridge.link.kind
    with bridge.lock:
        n = sum(1 for s in bridge.table.slots if s)
        q = len(bridge.approvals.items)
    link = {"usb": "USB 연결", "ble": "BLE 연결", None: "장치 없음"}[kind]
    notice = getattr(bridge.link, "notice", "")   # USB 장치를 고르지 못함 (여럿 꽂힘)
    return (f"{link} · 세션 {n}" + (f" · 승인 대기 {q}" if q else "")
            + (" · 장치 키 없음" if key_needed(bridge) else "")
            + (" · 사용량: Claude 로그인 필요" if bridge.login_needed else "") + (f" · {notice}" if notice else ""))


def key_needed(bridge) -> bool:
    """BLE 로 연결된 장치에 이 PC 의 서명 키가 없음 — 버튼·승인이 모두 거부되는 상태"""
    return bool(bridge.key_mismatch) and bridge.link.kind == "ble"


# 장치 키가 없을 때 메뉴에 보여 줄 안내 (이유 포함)
KEY_HELP = (
    "⚠ 장치 버튼·승인이 잠겨 있습니다 — USB 케이블로 PC 에 한 번 연결하세요 (키 자동 등록)",
    "이유: 같은 이름의 가짜 BLE 장치가 승인 신호를 보내지 못하게, 장치 신호는 서명 키로 확인합니다",
    "키는 무선으로 새지 않게 USB 로만 등록합니다 — 펌웨어를 다시 올려 키가 지워졌을 때도 필요",
)


def hooks_action(install: bool, port: int) -> str:
    """~/.claude/settings.json 에 우리 훅·상태줄을 설치/제거하고 결과 문구를 돌려준다 (기존 설정 보존·백업)."""
    path = hooks_config.DEFAULT_SETTINGS
    try:
        if install:
            backup = hooks_config.install(path, port)
            kept = " · 기존 statusLine 유지(사용량 표시 안 됨)" if hooks_config.statusline_kept(path, port) else ""
            return "훅 설치 완료" + (f" (백업 {backup.name})" if backup else "") + kept
        removed, backup = hooks_config.uninstall(path, port)
        return f"훅 {removed}개 제거" + (f" (백업 {backup.name})" if backup else "")
    except Exception as e:                 # JSON 파싱 실패·권한 오류 등 — 트레이는 계속 돈다
        return f"훅 {'설치' if install else '제거'} 실패: {e}"


def buzzer_on(path):
    """부저가 켜져 있는지 (설정 파일 [device] mute 의 반대). 설정 오류면 None."""
    try:
        return not commands.load_config(path).mute
    except commands.ConfigError:
        return None


def toggle_buzzer(path) -> str:
    """부저 켜기/끄기 — 설정 파일 mute 를 뒤집는다 (데몬이 수정 시각을 보고 장치에 보냄). 실패하면 이유 문구, 성공하면 ""."""
    on = buzzer_on(path)
    if on is None:
        return "부저 설정 실패: 설정 파일 오류 — 설정 파일 열기로 고쳐 주세요"
    try:
        commands.set_mute(path, on)        # 켜져 있으면 mute = true
        return ""
    except (OSError, commands.ConfigError) as e:
        return f"부저 설정 실패: {e}"


def screen_off_min(path):
    """설정 파일 [device] screen_off (분). 설정 오류면 None."""
    try:
        return commands.load_config(path).screen_off
    except commands.ConfigError:
        return None


def set_screen_off(path, minutes: int) -> str:
    """화면 자동 꺼짐 시간을 설정 파일에 쓴다 (데몬이 수정 시각을 보고 장치에 보냄). 실패하면 이유 문구, 성공하면 ""."""
    try:
        commands.set_screen_off(path, minutes)
    except commands.ConfigError as e:
        return f"화면 꺼짐 설정 실패: {e}"
    return ""


def screen_off_label(minutes: int) -> str:
    return "끄지 않음" if minutes == 0 else f"{minutes}분"


def auto_update_on(path) -> bool:
    """설정 파일 [update] auto (기본 켜짐). 설정 오류면 켜진 것으로 본다 — 고친 버전으로 바뀔 수 있게."""
    try:
        return commands.load_config(path).auto_update
    except Exception:                      # ConfigError · 읽기 실패 — 업데이트 스레드는 죽지 않게
        return True


def update_loop(updater, icon, bridge, config_path, wake: threading.Event, log=print):
    """자동 업데이트 스레드. 새 버전을 설치하면 승인 대기가 끝나길 기다렸다가 새 앱을 띄우고 트레이를 끝낸다."""
    wake.wait(UPDATE_FIRST_SEC)
    while True:
        manual = wake.is_set()
        wake.clear()
        if (manual or auto_update_on(config_path)) and updater.run_once():
            while bridge.approvals.items:          # 붙잡고 있는 권한 요청을 끊지 않게
                time.sleep(REFRESH_SEC)
            try:
                updater.relaunch()
            except Exception as e:
                updater.status = f"다시 시작 실패: {e} — 앱을 직접 다시 여세요"[:80]
                log(f"[update] {updater.status}")
                icon.update_menu()
                return
            icon.stop()
            return
        if manual and not updater.status:
            updater.status = f"최신 버전입니다 (v{VERSION})"
        icon.update_menu()
        wake.wait(UPDATE_EVERY_SEC)


def show_error(message: str):
    """데몬을 시작하지 못했을 때 이유를 메뉴에 보여 주고 종료만 할 수 있는 아이콘 (조용히 꺼지지 않게)"""
    icon = pystray.Icon("agent_monitor", make_icon(COLORS["error"]), f"Agent Monitor — {message}", menu=pystray.Menu(
        pystray.MenuItem(f"Agent Monitor v{VERSION}", None, enabled=False),
        pystray.MenuItem(message, None, enabled=False),
        pystray.MenuItem("종료", lambda: icon.stop()),
    ))
    icon.run()


def main(args, start_daemon, log=print):
    try:
        bridge, server = start_daemon(args)
    except OSError:                        # 훅 포트가 이미 사용 중 — 다른 Agent Monitor(소스 데몬 포함)가 실행 중
        return show_error(f"포트 {args.http_port} 사용 중 — 실행 중인 다른 Agent Monitor 를 먼저 종료하세요")
    threading.Thread(target=server.serve_forever, daemon=True).start()

    result = {"text": ""}                  # 마지막 훅 설치/제거 결과 (메뉴에 표시)

    def run_hooks(install):
        result["text"] = hooks_action(install, args.http_port)
        icon.update_menu()

    def on_toggle_buzzer():
        msg = toggle_buzzer(args.config)
        if msg or result["text"].startswith("부저"):   # 실패 문구만 보여 주고, 성공하면 지난 실패 문구를 지운다
            result["text"] = msg
        icon.update_menu()

    def on_screen_off(minutes):
        msg = set_screen_off(args.config, minutes)
        if msg or result["text"].startswith("화면 꺼짐"):   # 실패 문구만 보여 주고, 성공하면 지난 실패 문구를 지운다
            result["text"] = msg
        icon.update_menu()

    def on_login():
        result["text"] = claude_login.open_login()
        icon.update_menu()

    def screen_off_item(minutes):
        return pystray.MenuItem(screen_off_label(minutes), lambda: on_screen_off(minutes), radio=True,
                                checked=lambda _item: screen_off_min(args.config) == minutes)

    updater = Updater(PROJECT, APP_NAME, VERSION, log=log)
    update_wake = threading.Event()

    def check_update():
        updater.status = "업데이트 확인 중…"
        icon.update_menu()
        update_wake.set()

    def state_color():
        return COLORS["approve"] if bridge.approvals.items else COLORS[bridge.link.kind]

    icon = pystray.Icon("agent_monitor", make_icon(state_color()), f"Agent Monitor {VERSION}", menu=pystray.Menu(
        pystray.MenuItem(f"Agent Monitor v{VERSION}", None, enabled=False),
        pystray.MenuItem(lambda _item: status_text(bridge), None, enabled=False),
        *[pystray.MenuItem(line, None, enabled=False, visible=lambda _item: key_needed(bridge)) for line in KEY_HELP],
        pystray.MenuItem("부저 소리", on_toggle_buzzer, checked=lambda _item: bool(buzzer_on(args.config)),
                         enabled=lambda _item: buzzer_on(args.config) is not None),
        pystray.MenuItem("화면 자동 꺼짐", pystray.Menu(*[screen_off_item(m) for m in commands.SCREEN_OFF_CHOICES]),
                         enabled=lambda _item: screen_off_min(args.config) is not None),
        pystray.MenuItem("설정 파일 열기", lambda: open_file(args.config)),
        pystray.MenuItem("Claude Code 훅 설치", lambda: run_hooks(True)),
        pystray.MenuItem("Claude Code 훅 제거", lambda: run_hooks(False)),
        pystray.MenuItem("Claude 로그인", on_login),
        pystray.MenuItem(lambda _item: result["text"], None, enabled=False,
                         visible=lambda _item: bool(result["text"])),
        pystray.MenuItem("업데이트 확인", check_update),
        pystray.MenuItem(lambda _item: updater.status, None, enabled=False,
                         visible=lambda _item: bool(updater.status)),
        pystray.MenuItem("종료", lambda: icon.stop()),
    ))

    def refresh():
        last = None
        while True:
            color = state_color()
            if color != last:
                icon.icon = make_icon(color)
                last = color
            icon.title = f"Agent Monitor {VERSION} — {status_text(bridge)}"
            icon.update_menu()
            time.sleep(REFRESH_SEC)

    threading.Thread(target=refresh, daemon=True).start()
    threading.Thread(target=update_loop, args=(updater, icon, bridge, args.config, update_wake, log),
                     daemon=True).start()
    icon.run()
    server.shutdown()
