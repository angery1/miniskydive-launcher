"""Offline tests for official model discovery. No credentials or external requests."""
from __future__ import annotations

import http.client
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "bin"))
import mini_keys as keys


class CatalogTests(unittest.TestCase):
    def query(self, provider, replies, secret="test-placeholder"):
        with patch.object(http.client, "HTTPSConnection") as connect:
            connection = connect.return_value
            response = connection.getresponse.return_value
            def read(_):
                return json.dumps(replies.pop(0)).encode()
            response.read.side_effect = read
            response.status = 200
            result = keys.catalog(provider, secret)
            return result, connect.call_args_list, connection.request.call_args_list

    def test_deepseek_official_modalities(self):
        rows, hosts, calls = self.query("deepseek", [{"data": [
            {"id": "sample-pro", "input_modalities": ["text"]},
            {"id": "sample-flash", "input_modalities": ["text", "image"], "output_modalities": ["text"]},
        ]}])
        self.assertEqual(rows, [("sample-flash", "image"), ("sample-pro", "no_image")])
        self.assertEqual(hosts[0].args, ("api.deepseek.com",))
        self.assertEqual(calls[0].args, ("GET", "/models"))

    def test_openai_official_pagination_and_dedup(self):
        pages = [{"data": [{"id": "gpt-5"}, {"id": "text-embedding-3-small"}],
                  "last_id": "a/b:1", "has_more": True},
                 {"data": [{"id": "gpt-5"}, {"id": "gpt-4.1-mini"}], "has_more": False}]
        rows, hosts, calls = self.query("openai", pages)
        self.assertEqual(rows, [("gpt-5", "candidate"), ("gpt-4.1-mini", "candidate"),
                                ("text-embedding-3-small", "other")])
        self.assertEqual([h.args[0] for h in hosts], ["api.openai.com"] * 2)
        self.assertEqual([c.args for c in calls], [("GET", "/v1/models"), ("GET", "/v1/models?after=a%2Fb%3A1")])
        for req in calls:
            self.assertEqual(req.kwargs["headers"]["Authorization"], "Bearer test-placeholder")

    def test_no_redirect_or_error_body(self):
        with patch.object(http.client, "HTTPSConnection") as connect:
            response = connect.return_value.getresponse.return_value
            for code, result in ((301, "network"), (302, "network"), (307, "network"),
                                 (401, "auth"), (403, "permission"), (429, "rate"), (503, "network")):
                response.status = code
                self.assertEqual(keys.catalog("openai", "example"), result)
                response.read.assert_not_called()
            self.assertEqual(connect.call_count, 7)

    def test_input_validation_and_no_credential_echo(self):
        rows, _, _ = self.query("openai", [{"data": [
            {"id": "valid", "description": "ignored"}, {"id": "bad\nid"}, {"id": "not allowed"},
            {"id": "test-placeholder"}, {"id": None}, None, {"id": "x" * 121}]}])
        self.assertEqual(rows, [("valid", "other")])
        self.assertEqual(self.query("openai", [{"data": []}])[0], "empty")
        self.assertEqual(self.query("openai", [{"data": "invalid"}])[0], "invalid")

    def test_reject_repeated_cursor(self):
        page = {"data": [{"id": "gpt-5"}], "has_more": True, "last_id": "gpt-5"}
        self.assertEqual(self.query("openai", [page, page])[0], "invalid")

    def test_explicit_metadata_overrides_name(self):
        self.assertEqual(keys.model_kind("openai", {"id": "gpt-5", "input_modalities": ["text"]}), "no_image")
        self.assertEqual(keys.model_kind("openai", {"id": "gpt-5", "output_modalities": ["audio"]}), "no_text")
        self.assertEqual(keys.model_kind("openai", {"id": "gpt-4o", "shutdown_date": "2000-01-01"}), "retired")
        self.assertEqual(keys.model_kind("openai", {"id": "gpt-4o-audio-preview"}), "other")

    def test_never_query_a_custom_address(self):
        with patch.object(http.client, "HTTPSConnection") as connect:
            self.assertEqual(keys.catalog("https://example.invalid", "example"), "missing")
            self.assertEqual(keys.catalog("deepseek", ""), "missing")
            connect.assert_not_called()

    def test_new_credential_bound_to_provider(self):
        with patch.object(keys, "protect", return_value=b"deepseek\nexample"), patch.object(keys, "catalog") as get:
            self.assertEqual(keys.catalog_worker("openai", b"encrypted"), "auth")
            get.assert_not_called()
        with patch.object(keys, "get", return_value="") as read, patch.object(keys, "catalog") as get:
            self.assertEqual(keys.catalog_worker("openai", b""), "missing")
            read.assert_called_once_with("openai")
            get.assert_not_called()


if __name__ == "__main__":
    unittest.main()
