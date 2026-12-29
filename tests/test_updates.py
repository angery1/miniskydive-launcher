"""Offline checks use synthetic program files. No existing settings are opened."""
import datetime
import io
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "bin"))
import update_center as u


class ProtocolTests(unittest.TestCase):
    def test_version_numbers_and_downgrades(self):
        self.assertGreater(u.version("1.12.0"), u.version("1.9.15"))
        for bad in ("v1.1.1", "2.0.0-rc1", "1.2", "1.1.1/evil", "01.2.3", "1.1.1\n"):
            with self.assertRaises(u.UpdateError):
                u.version(bad)
        with tempfile.TemporaryDirectory() as folder, patch.object(u, "download") as network:
            u_path = Path(folder)
            (u_path / "version.txt").write_text("1.1.0")
            with self.assertRaises(u.UpdateError) as error:
                u.stable_package(u_path, "1.0.0")
            self.assertEqual(error.exception.code, u.NO_CHANGE)
            network.assert_not_called()

    def test_redirect_restrictions(self):
        for bad in ("http://github.com/", "https://github.com.evil.invalid/",
                    "https://user@github.com/", "file:///other", "https://127.0.0.1/"):
            with self.assertRaises(u.UpdateError):
                u.checked_url(bad)
        self.assertEqual(u.checked_url(u.API), u.API)

    def test_zip_validation(self):
        for name in ("../outside", "core/../../private", "core/code:stream", "a\\b", "/abs", "a./b"):
            f = io.BytesIO()
            with zipfile.ZipFile(f, "w") as z:
                z.writestr(name, b"x")
            if name == "a\\b":
                # zipfile normalises the separator at write time on Windows.
                f = io.BytesIO(f.getvalue().replace(b"a/b", b"a\\b"))
            with zipfile.ZipFile(f) as z, self.assertRaises(u.UpdateError):
                u.safe_archive(z)
        f = io.BytesIO()
        with zipfile.ZipFile(f, "w") as z:
            z.writestr("a/B", b"x")
            z.writestr("A/b", b"x")
        with zipfile.ZipFile(f) as z, self.assertRaises(u.UpdateError):
            u.safe_archive(z)

    def test_bad_release_digest(self):
        tag = "1.2.0"
        name = "SHA256SUMS.txt"
        buf = b"bogus"
        release = dict(assets=[dict(name=name, size=len(buf), state="uploaded",
            browser_download_url=f"https://github.com/{u.REPO}/releases/download/v{tag}/{name}",
            digest="sha256:" + "0" * 64)])
        with tempfile.TemporaryDirectory() as folder, patch.object(u, "get_release", return_value=(tag, release)), \
                patch.object(u, "download", return_value=buf):
            with self.assertRaises(u.UpdateError) as error:
                u.stable_package(Path(folder), tag)
            self.assertEqual(error.exception.code, u.UNTRUSTED)

    def test_offline_is_not_current(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(u, "download", side_effect=OSError):
            root = Path(folder)
            self.assertEqual(u.check(root), u.OFFLINE)
            state = json.loads((root / u.CACHE).read_text())
            self.assertEqual(state, {"date": datetime.date.today().isoformat(), "release": "", "main": ""})

    def test_changed_preview_head(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(u, "upstream_head", return_value="a" * 40):
            root = Path(folder)
            (root / "upstream.lock.json").write_bytes((u.ROOT / "upstream.lock.json").read_bytes())
            with self.assertRaises(u.UpdateError) as error:
                u.core_package(root, "b" * 40, True)
            self.assertEqual(error.exception.code, u.NO_CHANGE)

    def test_unmanaged_paths(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for name in ("config/profiles.toml", "private/credentials", "runtime/desktop.lock",
                         "app/.venv/Scripts/python.exe", "core/../config/settings", "state/session"):
                with self.assertRaises(u.UpdateError):
                    u.snapshot(root, {name: b"x"})
            for path in ("a/../b", "/tmp/test", "abc:stream", "AUX.py", "CON/a", "core/abc."):
                with self.assertRaises(u.UpdateError):
                    u.target(root, path)


@unittest.skipUnless(os.name == "nt", "Tests use Windows file locking")
class TransactionTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.old = {"MiniSkydive.exe": b"old", "version.txt": b"1.0.0"}
        self.new = {"MiniSkydive.exe": b"new", "version.txt": b"1.1.0", "bin/mini_mcp.py": b"pass"}
        self.guard = {"private/example.dpapi": os.urandom(32), "config/profiles.toml": os.urandom(32),
                      "workspace/task": os.urandom(32), "app/settings": os.urandom(32)}
        for name, data in {**self.old, **self.guard}.items():
            f = self.root / name
            f.parent.mkdir(exist_ok=True)
            f.write_bytes(data)

    def tearDown(self):
        for name, data in self.guard.items():
            self.assertEqual((self.root / name).read_bytes(), data)

    def check_old(self):
        self.assertFalse(u.snapshot(self.root, self.old))
        self.assertFalse((self.root / "bin/mini_mcp.py").exists())
        self.assertFalse((self.root / u.JOURNAL).exists())

    def test_apply_backup_undo_and_redo(self):
        u.transaction(self.root, self.new, verify=lambda _: None)
        self.assertFalse(u.snapshot(self.root, self.new))
        before = u.unpack_backup((self.root / u.PREVIOUS).read_bytes())
        self.assertEqual(before, {**self.old, "bin/mini_mcp.py": None})
        u.restore(self.root, verify=lambda _: None)
        self.check_old()
        u.restore(self.root, verify=lambda _: None)
        self.assertFalse(u.snapshot(self.root, self.new))

    def test_health_check_fails(self):
        def fail(_):
            raise RuntimeError("Synthetic failure")
        with self.assertRaises(u.UpdateError) as error:
            u.transaction(self.root, self.new, verify=fail)
        self.assertEqual(error.exception.code, u.REVERTED)
        self.check_old()

    def test_write_fails_halfway(self):
        original = u.atomic

        def unavailable(path, data, **kwargs):
            if path.name == "MiniSkydive.exe" and data == b"new":
                raise PermissionError()
            return original(path, data, **kwargs)
        with patch.object(u, "atomic", side_effect=unavailable):
            with self.assertRaises(u.UpdateError) as error:
                u.transaction(self.root, self.new)
        self.assertEqual(error.exception.code, u.REVERTED)
        self.check_old()

    def test_recover_interrupted_commit(self):
        previous = u.snapshot(self.root, self.new)
        u.atomic(self.root / u.JOURNAL, u.pack(previous, "1.0.0"))
        u.write_changes(self.root, self.new)
        u.restore(self.root, verify=lambda _: None)
        self.check_old()

    def test_busy(self):
        with u.exclusive(self.root), self.assertRaises(u.UpdateError) as error:
            u.transaction(self.root, self.new)
        self.assertEqual(error.exception.code, u.BUSY)
        self.check_old()

    def test_abort_before_write(self):
        with self.assertRaises(u.UpdateError) as error:
            u.transaction(self.root, self.new, confirm=lambda: False)
        self.assertEqual(error.exception.code, u.CANCELLED)
        self.assertFalse((self.root / u.PREVIOUS).exists())
        self.check_old()


if __name__ == "__main__":
    unittest.main()
