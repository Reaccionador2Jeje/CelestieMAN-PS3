import importlib.util
import pathlib
import unittest

MODULE_PATH = pathlib.Path(__file__).with_name("agent.py")
SPEC = importlib.util.spec_from_file_location("celestie_agent", MODULE_PATH)
agent = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(agent)

class AgentTests(unittest.TestCase):
    def test_action_allowlist(self):
        self.assertIn("system_info", agent.ALLOWED_ACTIONS)
        for invalid in ("shell:whoami", "../../etc/passwd"):
            with self.assertRaises(ValueError):
                agent.perform_action(invalid)
    def test_system_info_has_expected_fields(self):
        result = agent.system_info()
        for field in ("hostname", "distribution", "kernel", "architecture", "cpu_count"):
            self.assertIn(field, result)
    def test_status_is_json_serializable(self):
        import json
        payload = agent.collect_status()
        self.assertTrue(json.dumps(payload))
        self.assertIn("storage", payload)
        self.assertIn("memory", payload)
    def test_storage_is_nonnegative(self):
        result = agent.storage_info()
        self.assertGreaterEqual(result["total_bytes"], 0)
        self.assertGreaterEqual(result["free_bytes"], 0)

if __name__ == "__main__":
    unittest.main()
