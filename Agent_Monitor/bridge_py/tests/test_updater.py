"""
@file test_updater.py
@brief 자동 업데이트(updater.py) 단위 테스트 — 네트워크 없이 가짜 피드·다운로드로 확인
@details 실행: cd Agent_Monitor/bridge_py && python3 -m unittest discover -s tests -v
"""
import io
import json
import re
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE.parent))

import commands  # noqa: E402
import updater  # noqa: E402
from updater import Updater, UpdateError  # noqa: E402

ROOT = HERE.parents[2]


def feed(version="0.9.0", platforms=("macos-arm64", "windows-x64")):
    return {"schemaVersion": 1, "clients": [
        {"project": "Stats_Monitor", "app": "StatsMonitor", "version": "9.9.9", "platforms": list(platforms)},
        {"project": "Agent_Monitor", "app": "AgentMonitor", "version": version, "platforms": list(platforms)}]}


class FakeNet:
    """URL → 응답 (dict 는 JSON, bytes 는 파일). 받은 URL 을 기록한다."""

    def __init__(self, routes):
        self.routes, self.seen = routes, []

    def fetch_json(self, url, accept="application/json"):
        self.seen.append(url)
        r = self.routes.get(url)
        if isinstance(r, Exception) or r is None:
            raise r or OSError(f"404 {url}")
        return r

    def opener(self, url, accept="*/*"):
        self.seen.append(url)
        r = self.routes.get(url)
        if not isinstance(r, bytes):
            raise OSError(f"404 {url}")
        return io.BytesIO(r)


def api_url(tag):
    return f"https://api.github.com/repos/worynim/DeskStream/releases/tags/{tag}"


class TestVersionAndFeed(unittest.TestCase):
    def test_is_newer(self):
        self.assertTrue(updater.is_newer("0.8.5", "0.8.4"))
        self.assertTrue(updater.is_newer("0.10.0", "0.9.9"))     # 문자열 비교가 아니라 숫자 비교
        self.assertFalse(updater.is_newer("0.8.4", "0.8.4"))
        self.assertFalse(updater.is_newer("0.8.3", "0.8.4"))
        self.assertFalse(updater.is_newer("abc", "0.8.4"))

    def test_platform_id(self):
        self.assertEqual(updater.platform_id("darwin", "arm64"), "macos-arm64")
        self.assertEqual(updater.platform_id("win32", "AMD64"), "windows-x64")
        self.assertIsNone(updater.platform_id("darwin", "x86_64"))   # 인텔 Mac 빌드는 없음
        self.assertIsNone(updater.platform_id("linux", "x86_64"))

    def test_latest_from_feed(self):
        self.assertEqual(updater.latest_from_feed(feed(), "Agent_Monitor", "macos-arm64"), "0.9.0")
        self.assertIsNone(updater.latest_from_feed(feed(platforms=["windows-x64"]), "Agent_Monitor", "macos-arm64"))
        self.assertIsNone(updater.latest_from_feed({"schemaVersion": 2}, "Agent_Monitor", "macos-arm64"))
        self.assertIsNone(updater.latest_from_feed(feed(), "Nope", "macos-arm64"))

    def test_asset_name_matches_web_and_ci(self):
        """다운로드 URL 규칙은 웹 플래셔(web/src/config.ts)·빌드 CI 와 같아야 한다"""
        tag, name, url = updater.asset_name("Agent_Monitor", "AgentMonitor", "0.9.0", "macos-arm64")
        self.assertEqual(tag, "Agent_Monitor-client-v0.9.0")
        self.assertEqual(name, "AgentMonitor-0.9.0-macos-arm64.zip")
        self.assertEqual(url, "https://github.com/worynim/DeskStream/releases/download/"
                              "Agent_Monitor-client-v0.9.0/AgentMonitor-0.9.0-macos-arm64.zip")
        self.assertTrue(updater.asset_name("A", "B", "1.0.0", "windows-x64")[1].endswith("-windows-x64.exe"))
        web = (ROOT / "web" / "src" / "config.ts").read_text(encoding="utf-8")
        self.assertIn("${client.project}-client-v${client.version}", web)
        self.assertIn("${client.app}-${client.version}-${platform}.${ext}", web)

    def test_feed_url_is_the_web_flasher_clients_json(self):
        clients = json.loads((ROOT / "firmware" / "clients.json").read_text(encoding="utf-8"))
        self.assertTrue(updater.FEED_URL.endswith("/firmware/clients.json"))
        from version import VERSION
        self.assertEqual(updater.latest_from_feed(clients, "Agent_Monitor", "macos-arm64"), VERSION)

    def test_install_target_macos(self):
        app = updater.install_target("/Applications/AgentMonitor.app/Contents/MacOS/AgentMonitor", "darwin")
        self.assertEqual(app.name, "AgentMonitor.app")
        with self.assertRaises(UpdateError):
            updater.install_target("/usr/local/bin/python3", "darwin")


def big(prefix=b""):
    return prefix + b"\0" * (updater.MIN_SIZE + 10)


def mac_zip(app="AgentMonitor"):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        z.writestr(f"{app}.app/Contents/MacOS/{app}", b"new-binary")
        z.writestr(f"{app}.app/Contents/padding", big())
    return buf.getvalue()


def unzip(archive, dest):
    with zipfile.ZipFile(archive) as z:
        z.extractall(dest)


class TestInstall(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)
        self.logs = []

    def tearDown(self):
        self.tmp.cleanup()

    def make_updater(self, routes, plat, target, frozen=True):
        net = FakeNet(routes)
        up = Updater("Agent_Monitor", "AgentMonitor", "0.8.4", log=self.logs.append, frozen=frozen,
                     fetch_json=net.fetch_json, opener=net.opener, plat=plat, target=target, unzip=unzip)
        return up, net

    def test_windows_swap(self):
        exe = self.dir / "AgentMonitor.exe"
        exe.write_bytes(b"MZold")
        data = big(b"MZ")
        _, _, url = updater.asset_name("Agent_Monitor", "AgentMonitor", "0.9.0", "windows-x64")
        up, net = self.make_updater({updater.FEED_URL: feed(), url: data}, "windows-x64", exe)
        self.assertTrue(up.run_once())
        self.assertEqual(exe.read_bytes(), data)
        self.assertEqual((self.dir / "AgentMonitor.exe.old").read_bytes(), b"MZold")
        self.assertEqual(up.pending, (exe, None))
        self.assertIn("설치됨", up.status)
        updater.cleanup_leftovers(exe)                       # 다음 실행 때 .old 정리
        self.assertFalse((self.dir / "AgentMonitor.exe.old").exists())

    def test_macos_swap(self):
        app = self.dir / "AgentMonitor.app"
        (app / "Contents" / "MacOS").mkdir(parents=True)
        (app / "Contents" / "MacOS" / "AgentMonitor").write_bytes(b"old-binary")
        _, _, url = updater.asset_name("Agent_Monitor", "AgentMonitor", "0.9.0", "macos-arm64")
        up, _ = self.make_updater({updater.FEED_URL: feed(), url: mac_zip()}, "macos-arm64", app)
        self.assertTrue(up.run_once())
        self.assertEqual((app / "Contents" / "MacOS" / "AgentMonitor").read_bytes(), b"new-binary")
        target, staging = up.pending
        self.assertEqual(target, app)
        self.assertEqual((staging / "old.app" / "Contents" / "MacOS" / "AgentMonitor").read_bytes(), b"old-binary")
        updater.cleanup_leftovers(app)                       # 다음 실행 때 임시 폴더 정리
        self.assertFalse(staging.exists())
        self.assertTrue(app.exists())

    def test_macos_bad_zip_keeps_old_app(self):
        app = self.dir / "AgentMonitor.app"
        (app / "Contents" / "MacOS").mkdir(parents=True)
        (app / "Contents" / "MacOS" / "AgentMonitor").write_bytes(b"old-binary")
        _, _, url = updater.asset_name("Agent_Monitor", "AgentMonitor", "0.9.0", "macos-arm64")
        up, _ = self.make_updater({updater.FEED_URL: feed(), url: mac_zip("Other")}, "macos-arm64", app)
        self.assertFalse(up.run_once())
        self.assertIn("업데이트 실패", up.status)
        self.assertEqual((app / "Contents" / "MacOS" / "AgentMonitor").read_bytes(), b"old-binary")
        self.assertEqual([p.name for p in self.dir.iterdir()], ["AgentMonitor.app"])   # 임시 폴더 안 남김

    def test_digest_mismatch_rejected(self):
        exe = self.dir / "AgentMonitor.exe"
        exe.write_bytes(b"MZold")
        tag, name, url = updater.asset_name("Agent_Monitor", "AgentMonitor", "0.9.0", "windows-x64")
        rel = {"assets": [{"name": name, "digest": "sha256:" + "0" * 64}]}
        up, _ = self.make_updater({updater.FEED_URL: feed(), url: big(b"MZ"), api_url(tag): rel},
                                  "windows-x64", exe)
        self.assertFalse(up.run_once())
        self.assertIn("SHA-256", up.status)
        self.assertEqual(exe.read_bytes(), b"MZold")

    def test_digest_match_accepted(self):
        import hashlib
        exe = self.dir / "AgentMonitor.exe"
        exe.write_bytes(b"MZold")
        data = big(b"MZ")
        tag, name, url = updater.asset_name("Agent_Monitor", "AgentMonitor", "0.9.0", "windows-x64")
        rel = {"assets": [{"name": name, "digest": "sha256:" + hashlib.sha256(data).hexdigest()}]}
        up, _ = self.make_updater({updater.FEED_URL: feed(), url: data, api_url(tag): rel}, "windows-x64", exe)
        self.assertTrue(up.run_once())

    def test_not_newer_does_nothing(self):
        exe = self.dir / "AgentMonitor.exe"
        exe.write_bytes(b"MZold")
        up, net = self.make_updater({updater.FEED_URL: feed("0.8.4")}, "windows-x64", exe)
        self.assertFalse(up.run_once())
        self.assertEqual(net.seen, [updater.FEED_URL])        # 피드만 보고 받지 않음
        self.assertEqual(up.status, "")

    def test_release_not_built_yet(self):
        """clients.json 은 올라왔는데 실행 파일 빌드가 아직이면(404) 그대로 두고 다음에 다시"""
        exe = self.dir / "AgentMonitor.exe"
        exe.write_bytes(b"MZold")
        up, _ = self.make_updater({updater.FEED_URL: feed()}, "windows-x64", exe)
        self.assertFalse(up.run_once())
        self.assertEqual(exe.read_bytes(), b"MZold")
        self.assertFalse((self.dir / "AgentMonitor.exe.old").exists())

    def test_offline(self):
        up, _ = self.make_updater({}, "windows-x64", self.dir / "x.exe")
        self.assertFalse(up.run_once())
        self.assertIn("확인 실패", up.status)

    def test_source_run_only_notifies(self):
        up, net = self.make_updater({updater.FEED_URL: feed()}, "macos-arm64", self.dir / "x.app", frozen=False)
        self.assertFalse(up.run_once())
        self.assertIn("v0.9.0", up.status)
        self.assertEqual(net.seen, [updater.FEED_URL])

    def test_unsupported_platform(self):
        up, net = self.make_updater({updater.FEED_URL: feed()}, "", self.dir / "x")
        self.assertFalse(up.run_once())
        self.assertEqual(net.seen, [])


class TestUpdateConfig(unittest.TestCase):
    def test_default_on(self):
        self.assertTrue(commands.parse_config({}).auto_update)

    def test_off(self):
        self.assertFalse(commands.parse_config({"update": {"auto": False}}).auto_update)

    def test_bad_value(self):
        with self.assertRaises(commands.ConfigError):
            commands.parse_config({"update": {"auto": "no"}})

    def test_example_has_update(self):
        import tomllib
        data = tomllib.loads(commands.EXAMPLE_PATH.read_text(encoding="utf-8"))
        self.assertIs(data["update"]["auto"], True)


class TestSpec(unittest.TestCase):
    def test_spec_bundles_updater(self):
        spec = (HERE.parent / "agent_monitor.spec").read_text(encoding="utf-8")
        self.assertTrue(re.search(r'hiddenimports=\[[^\]]*"updater"', spec))


class TestRunLoop(unittest.TestCase):
    class FakeUp:
        def __init__(self, results):
            self.results, self.status, self.current, self.relaunched = list(results), "", "1.0.0", False

        def run_once(self):
            return self.results.pop(0) if self.results else False

        def relaunch(self):
            self.relaunched = True

    def run_loop(self, up, **kw):
        import threading
        done = threading.Event()
        kw.setdefault("on_restart", done.set)
        t = threading.Thread(target=updater.run_loop, args=(up,), kwargs={"first": 0, "every": 0.01, "poll": 0.01, **kw},
                             daemon=True)
        t.start()
        return t, done

    def test_restarts_after_install(self):
        up = self.FakeUp([False, True])
        t, done = self.run_loop(up)
        self.assertTrue(done.wait(2))
        self.assertTrue(up.relaunched)

    def test_waits_until_can_restart(self):
        import time
        up, busy = self.FakeUp([True]), [True]
        t, done = self.run_loop(up, can_restart=lambda: not busy[0])
        time.sleep(0.1)
        self.assertFalse(done.is_set())             # 승인 대기·스트리밍 중에는 기다림
        busy[0] = False
        self.assertTrue(done.wait(2))

    def test_disabled_skips_auto_but_manual_checks(self):
        import threading
        import time
        up, wake = self.FakeUp([]), threading.Event()
        calls = []
        up.run_once = lambda: calls.append(1) or False
        self.run_loop(up, enabled=lambda: False, wake=wake, every=10)
        time.sleep(0.05)
        self.assertEqual(calls, [])
        wake.set()
        time.sleep(0.05)
        self.assertEqual(calls, [1])
        self.assertIn("최신 버전", up.status)


class TestOtherClients(unittest.TestCase):
    """같은 updater.py 를 쓰는 다른 PC 앱 (Stats_Monitor · Screen_To_OLEDs)"""
    CLIENTS = {  # 프로젝트: (updater.py 가 있는 폴더, VERSION 을 정하는 소스 파일)
        "Stats_Monitor": ("Stats_Monitor/client_py", "main.py"),
        "Screen_To_OLEDs": ("Screen_To_OLEDs", "screen_streamer.py"),
    }

    def test_updater_copies_identical(self):
        mine = (HERE.parent / "updater.py").read_text(encoding="utf-8")
        for folder, _ in self.CLIENTS.values():
            self.assertEqual((ROOT / folder / "updater.py").read_text(encoding="utf-8"), mine, folder)

    def test_versions_and_names_match(self):
        clients = {c["project"]: c for c in json.loads((ROOT / "firmware" / "clients.json").read_text())["clients"]}
        for project, (folder, src) in self.CLIENTS.items():
            code = (ROOT / folder / src).read_text(encoding="utf-8")
            spec = next((ROOT / folder).glob("*.spec")).read_text(encoding="utf-8")
            version = re.findall(r'^VERSION = "([^"]+)"', code, re.M)
            self.assertEqual(version, re.findall(r'^VERSION = "([^"]+)"', spec, re.M), project)
            self.assertEqual(version, [clients[project]["version"]], project)
            self.assertIn(f'PROJECT, APP_NAME = "{project}", "{clients[project]["app"]}"', code)
            self.assertTrue(re.search(r'hiddenimports=\[[^\]]*"updater"', spec), project)
            self.assertIn("certifi", (ROOT / folder / "requirements.txt").read_text(encoding="utf-8"), project)


if __name__ == "__main__":
    unittest.main()
