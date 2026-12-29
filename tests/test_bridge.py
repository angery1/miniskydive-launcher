"""Opt-in runtime smoke test; health only. Run after setup on Windows."""
import json
from pathlib import Path
import os
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(os.name == "nt" and (ROOT / "bin/MiniBridge.exe").is_file(), "Run setup first")
class Protocol(unittest.TestCase):
    def test_handshake_list_ping_health_and_eof(self):
        proc = subprocess.Popen([ROOT / "bin/MiniBridge.exe", "check"], cwd=ROOT,
                                stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                creationflags=subprocess.CREATE_NO_WINDOW)
        def call(seq, name, params):
            req = {"jsonrpc": "2.0", "method": name, "params": params, "id": seq}
            proc.stdin.write((json.dumps(req) + "\n").encode())
            proc.stdin.flush()
            response = json.loads(proc.stdout.readline())
            self.assertEqual(response["id"], seq)
            return response["result"]
        try:
            result = call(1, "initialize", {"protocolVersion": "2025-06-18"})
            self.assertEqual(result["protocolVersion"], "2025-06-18")
            self.assertEqual(call(2, "ping", {}), {})
            tools = call(3, "tools/list", {})["tools"]
            self.assertEqual([tool["name"] for tool in tools], ["computer_delegate"])
            self.assertNotIn("default", tools[0]["inputSchema"]["properties"]["provider"])
            result = call(4, "tools/call", {"name": "computer_delegate", "arguments": {}})
            state = json.loads(result["content"][0]["text"])
            self.assertEqual(state["status"], "ready")
            self.assertFalse(state["idle_screen_capture"])
        finally:
            proc.stdin.close()
            try:
                self.assertEqual(proc.wait(timeout=5), 0)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
                proc.stdout.close()
