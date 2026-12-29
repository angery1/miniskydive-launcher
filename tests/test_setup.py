"""Local-only tests. No user profiles, real keys, API calls or GUI needed."""
import json
import tempfile
import tomllib
import unittest
from pathlib import Path
from unittest.mock import patch
import setup_launcher as setup


class ClientConfigTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = Path(temp.name) / "test user"
        self.bridge = self.home / "工具" / "MiniBridge.exe"

    def test_codex_keeps_original_sections(self):
        original = b'[mcp_servers.example]\ncommand="example"\n# keep this\n'
        new = setup.merge_client("codex", original, self.bridge)
        self.assertTrue(new.startswith(original))
        servers = tomllib.loads(new.decode())["mcp_servers"]
        self.assertEqual(servers["example"], {"command": "example"})
        self.assertEqual(servers["miniskydive"]["command"], str(self.bridge.resolve()))
        self.assertEqual(servers["miniskydive"]["enabled_tools"], ["computer_delegate"])
        self.assertEqual(setup.merge_client("codex", new, self.bridge), new)

    def test_antigravity_preserves_unrelated_server(self):
        original = b'{"mcpServers":{"other":{"command":"example"}},"extra":42}'
        new = setup.merge_client("antigravity", original, self.bridge)
        parsed = json.loads(new)
        self.assertEqual(parsed["extra"], 42)
        self.assertEqual(parsed["mcpServers"]["other"]["command"], "example")
        self.assertEqual(parsed["mcpServers"]["miniskydive"]["args"], ["antigravity"])
        self.assertEqual(setup.merge_client("antigravity", new, self.bridge), new)

    def test_conflicts_not_overwritten(self):
        for client in ("codex", "antigravity"):
            new = setup.merge_client(client, b"", self.bridge)
            with self.assertRaises(ValueError):
                setup.merge_client(client, new, self.home / "other.exe")

    def test_default_profile_has_no_credentials(self):
        profile = tomllib.loads((setup.ROOT / "defaults/profiles.example.toml").read_text(encoding="utf-8"))
        for name in ("openai", "deepseek"):
            self.assertEqual(set(profile[name]), {"base_url", "model"})
            self.assertTrue(profile[name]["base_url"].startswith("https://"))

    def test_untrusted_runtime_edit_rejected(self):
        with patch.object(setup, "APP", self.home):
            self.home.mkdir()
            (self.home / "LICENSE").write_text("different", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "changed"):
                setup.runtime()

    def test_bad_json_rejected(self):
        with self.assertRaises(ValueError):
            setup.merge_client("antigravity", b"{ bad json", self.bridge)


if __name__ == "__main__":
    unittest.main()
