"""Talks to the server over its standard input and output, without any library."""
import base64
import json
import subprocess

VERSION = "2026-07-28"


class Failed(Exception):
    """The tool said what is wrong."""


class Client:
    def __init__(self, program, *arguments, environment=None):
        self.process = subprocess.Popen([program, *arguments], stdin=subprocess.PIPE, stdout=subprocess.PIPE, env=environment)
        self.last = 0

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.process.stdin.close()
        self.code = self.process.wait(20)
        self.process.stdout.close()

    def raw(self, line):
        self.process.stdin.write(line.encode() + b"\n")
        self.process.stdin.flush()
        return json.loads(self.process.stdout.readline())

    def request(self, method, params=None, stateless=True):
        self.last += 1
        params = dict(params or {})
        if stateless:
            params["_meta"] = {"io.modelcontextprotocol/protocolVersion": VERSION,
                               "io.modelcontextprotocol/clientInfo": {"name": "test", "version": "1"},
                               "io.modelcontextprotocol/clientCapabilities": {}}
        answer = self.raw(json.dumps({"jsonrpc": "2.0", "id": self.last, "method": method, "params": params}))
        assert answer["id"] == self.last, answer
        return answer

    def content(self, tool, **arguments):
        answer = self.request("tools/call", {"name": tool, "arguments": arguments})
        assert "result" in answer, answer
        if answer["result"]["isError"]:
            raise Failed(answer["result"]["content"][0]["text"])
        return answer["result"]["content"]

    def __call__(self, tool, **arguments):
        return json.loads(self.content(tool, **arguments)[-1]["text"])

    def picture(self, tool, **arguments):
        content = self.content(tool, **arguments)
        assert content[0]["mimeType"] == "image/png"
        return base64.b64decode(content[0]["data"])
