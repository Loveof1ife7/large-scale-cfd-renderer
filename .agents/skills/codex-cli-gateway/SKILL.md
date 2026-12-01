---
name: codex-cli-gateway
description: "Run, integrate, or debug project agent/model calls through gateways and the authenticated Codex CLI, loading ~/set_proxy.sh before launch. Use for ParaViewAgent, CodeAgent, or other programmatic agent orchestration; never substitute direct model HTTP/SDK calls."
---

# Codex CLI Gateway

## Required transport

The user's convention is:

```text
source ~/set_proxy.sh → host program → gateways.CodexCLIClient → codex exec
```

Apply it to every real model-backed agent call in the requested application,
including planning, visual review, code generation, repair, and retries.
Use the existing authenticated CLI. Do not replace it with `openai.OpenAI`, an
Agents SDK model provider, `requests`/`httpx`/`curl` model requests, or a custom
API endpoint. Do not request an API key as the normal setup step or silently
fall back to an API when the CLI fails. This is a transport rule, not a ban on
ordinary non-model HTTP operations the user's task requires.

`CodexCLIClient.responses.create(...)` is an SDK-shaped **local gateway method**:
it launches a CLI subprocess. Its name does not imply a direct Responses API
request. Inspect the implementation rather than replacing this method by name.

## Default model and reasoning

Unless the user or project explicitly selects otherwise, use
`model="gpt-6.1-sol"` and `reasoning_effort="high"` for every agent role.
Pass both explicitly to the `CodexCLIClient` constructor so gateway or global
CLI defaults cannot select a different model or effort.

## Load the proxy in the launching process

Use [scripts/run-with-proxy.sh](scripts/run-with-proxy.sh) to launch a host script,
project command, or standalone CLI call. Resolve this path relative to this skill.
The helper sources exactly `~/set_proxy.sh`, checks that a proxy variable was
exported, and executes the command with the inherited environment.

```bash
skill_dir="${CODEX_GATEWAY_SKILL_DIR:-$PWD/.agents/skills/codex-cli-gateway}"
bash "$skill_dir/scripts/run-with-proxy.sh" --check
bash "$skill_dir/scripts/run-with-proxy.sh" python3 agent_driver.py
```

For an existing launcher that already sources the same script, reuse it; do not
add redundant proxy configuration. Each new independent shell/launcher must load
the script. One parent may launch multiple gateway calls that inherit its exports.
Running `bash ~/set_proxy.sh` in a separate process does not set the parent's environment.
Do not hardcode proxy addresses, print proxy values, run `set -x` around setup,
or read/copy CLI credential files. A proxy script failure or missing exported proxy
must stop that launch; do not attempt an unproxied fallback.

## Reuse the active gateway

Locate `gateways/codex_cli_client.py`, its callers, and the runtime import path.
Read [references/gateway-contract.md](references/gateway-contract.md) when wiring
this gateway, handling images/JSON, or troubleshooting import ambiguity.

- Preserve the user's/project's explicit model, reasoning effort, timeouts and
  execution permissions. Set model selection on the client constructor; the
  compatibility `responses.create(model=...)` argument may be ignored.
- Give each role an appropriate artifact directory. Retain gateway invocation,
  result, response, and error records needed to diagnose real calls.
- For action-selection agents, let the CLI return structured decisions and let
  the existing host validate/execute them. In pv-dataset-agent, keep the existing
  read-only client and disabled CLI shell/delegation tools for these roles.
- Attach images as gateway `input_image` items when visual judgment is requested;
  mentioning a filename in text is not the same as attaching an image.
- Use `output_text` as the final response. `--json` produces an event stream,
  while `--output-schema` constrains the final answer. Validate parsed action
  names and arguments against the host's actual tool contracts.

In `$PV_DATASET_AGENT_ROOT`, the standard path is
`pv_dataset.driver.client()` and `--mode codex`. An example new-family run is:

```bash
skill_dir="${CODEX_GATEWAY_SKILL_DIR:-$PWD/.agents/skills/codex-cli-gateway}"
cd "${PV_DATASET_AGENT_ROOT:?Set PV_DATASET_AGENT_ROOT to the project directory}"
bash "$skill_dir/scripts/run-with-proxy.sh" \
  python3 -m pv_dataset build --manifest examples/tacc-manifest.json \
  --config examples/tacc-opacity-grounded-config.json --mode codex \
  --output workspace/tacc-opacity-grounded
```

This is an execution example, not an instruction to start a dataset build when
the user only requests a skill or code review. Use a new output path when the
project's frozen implementation/configuration contract changes. Agent decisions
remain in preview; the fixed production renderer does not acquire model calls.

## Failure handling and verification

Check CLI availability/version and the gateway actually imported. Diagnose proxy,
authentication, timeout, schema, or CLI exit failures from the saved call artifacts.
Do not retry indefinitely or switch transports; retry only after a plausible cause
has been addressed, and preserve evidence of failed attempts. Missing CLI login
requires the user's normal CLI authentication workflow, not credential extraction.

For integration checks, use the gateway's `dry_run=True` or a mocked CLI subprocess.
Label these as construction tests, not successful model inference. A real call is
successful only when the process succeeds, the final response exists, and its
contents satisfy the requested contract. Keep tool-execution success distinct
from visual/semantic task success. Creating this skill does not require a paid
model call.
