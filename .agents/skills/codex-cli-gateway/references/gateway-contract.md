# Existing gateway contract

Inspected in this workspace on 2026-10-07. Check installed code when its version
changes; this is the local adapter contract, not the OpenAI HTTP API contract.

## Sources and import resolution

- Project: `$PV_DATASET_AGENT_ROOT`.
- Core: `$PV_CORE_ROOT`.
- Host: `pv_dataset/driver.py`, `pv_dataset/bridge.py`, `pv_dataset/agents.py`.
- Structured callbacks: `gateways/agent_callbacks.py`.

The two gateway files were byte-identical when inspected. `attach_pvcore()` puts
the core root first on `sys.path`; a later import may use the core copy, while a
previously imported module remains cached. Inspect
`gateways.codex_cli_client.__file__` in the actual host import sequence before
assuming which file controls execution. Do not modify the external core merely
to implement a new local caller.

## Python call

Run this host under `run-with-proxy.sh`. `project_root` must be an existing,
authorized workspace; `agent_config` comes from the current project configuration.

```python
import json
from gateways.codex_cli_client import CodexCLIClient

client = CodexCLIClient(
    workspace=project_root,
    artifact_root=run_dir / "model-calls" / "planner",
    model=agent_config.get("model", "gpt-6.1-sol"),
    reasoning_effort=agent_config.get("reasoning_effort", "high"),
    timeout=agent_config["model_timeout"],
    sandbox="read-only",
    approval_policy="never",
    config_overrides={"features.shell_tool": False, "features.multi_agent": False},
)
response = client.responses.create(
    input=[{"role": "user", "content": [{"type": "input_text", "text": task}]}],
    text={"format": {
        "type": "json_schema", "name": "agent_decision", "strict": True,
        "schema": output_schema,
    }},
)
decision = json.loads(response.output_text)
# Validate decision and its arguments with the host tool registry before execution.
```

There is no `complete()`, `respond_json()`, or `response_json()` on this adapter.
The constructor owns model choice; `responses.create` ignores its compatibility
`model` and `temperature` arguments. Prefer explicit model configuration because
project and gateway defaults can differ. Omit `proxy=` and proxy environment
overrides so the user's sourced script remains authoritative.

To attach a local image, append an input content item:

```python
{"type": "input_image", "image_path": str(image_path.resolve())}
```

The adapter also accepts image data URLs. It does not accept remote HTTP image
URLs. The gateway materializes attachments and passes `--image` to Codex.

## Process and outputs

The inspected adapter builds an argv list (no shell interpolation) containing
`codex exec --ignore-user-config --skip-git-repo-check --ephemeral`, explicit
workspace/model/sandbox/config overrides, `--json`, optional `--output-schema`,
`-o <response file>`, and `-` for prompt stdin. Top-level `--search`, when requested,
must precede `exec`. `--ignore-user-config` does not remove CLI authentication.

It inherits `os.environ`, applies explicit overrides, and removes `OPENAI_API_KEY`
and `OPENAI_BASE_URL` from the child environment. It does not source the proxy
script itself; the launching parent must do that. Do not override away the
inherited proxy or redirect calls to an API provider.

With `artifact_root`, each call retains `prompt.txt`, `invocation.json`, optional
`schema.json`, `events.jsonl`, `stderr.log`, `result.json`, and the final
`response.json` or `response.txt`. Image data-URL attachments are retained too.
Without `artifact_root`, its temporary files are removed after the call. Avoid
printing entire logs or prompts when they contain sensitive project content.

`dry_run=True` records command/prompt/schema but sends no model request and returns
empty `output_text`; do not parse that as a real answer. Nonzero CLI exit, timeout,
or missing final-response file raises an error. A timeout kills the CLI process
group. The host still validates JSON and action semantics after a successful exit.

Official background for `codex exec`, event output and JSON schemas:
[Codex non-interactive mode](https://learn.chatgpt.com/docs/non-interactive-mode).
Local checks used `codex --version` and `codex exec --help` (0.160.0 at inspection).
