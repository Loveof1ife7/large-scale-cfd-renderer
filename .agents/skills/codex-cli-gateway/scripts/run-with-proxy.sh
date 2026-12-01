#!/usr/bin/env bash
# Source the user's proxy in the same process tree as the gateway/CLI.
set -eo pipefail
if [[ $# -eq 0 ]]; then
    echo 'Usage: run-with-proxy.sh --check | COMMAND [ARG ...]' >&2
    exit 2
fi
gateway_proxy_script="$HOME/set_proxy.sh"
if [[ ! -r "$gateway_proxy_script" ]]; then
    echo 'Cannot read ~/set_proxy.sh; agent launch stopped.' >&2
    exit 1
fi
# Source scripts may reference unset variables, so do not impose nounset on them.
# Suppress setup output; it may contain proxy URLs or credentials.
set +x
if ! source "$gateway_proxy_script" >/dev/null 2>&1; then
    echo 'Proxy setup failed; agent launch stopped.' >&2
    exit 1
fi
if ! command -v codex >/dev/null 2>&1; then
    echo 'Codex CLI is not on PATH; agent launch stopped.' >&2
    exit 1
fi
if ! python3 -c 'import os, sys; sys.exit(0 if any(os.environ.get(k) for k in ("https_proxy", "HTTPS_PROXY", "all_proxy", "ALL_PROXY", "http_proxy", "HTTP_PROXY")) else 1)'; then
    echo 'Proxy setup did not export a proxy variable; agent launch stopped.' >&2
    exit 1
fi
if [[ "$1" == --check ]]; then
    if [[ $# -ne 1 ]]; then
        echo '--check takes no additional arguments.' >&2
        exit 2
    fi
    codex --version
    echo 'Proxy environment loaded; no model request sent.'
    exit 0
fi
exec "$@"
