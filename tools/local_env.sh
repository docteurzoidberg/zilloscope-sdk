# Settings of the local installation for the shell tools, sourced (`. tools/local_env.sh`), as tools/local_env.py
# does for Python: `zs_env KEY` prints the value of KEY from the environment, else from .env at the repository root
# (not in git), else from .env.example (in git). Values are read literally, backslashes included.
zs_env() {
    local key=$1 root file value
    root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
    if [ -n "${!key:-}" ]; then
        printf '%s' "${!key}"
        return
    fi
    for file in "$root/.env" "$root/.env.example"; do
        [ -f "$file" ] || continue
        value=$(sed -n "s/^$key=//p" "$file" | tail -n 1)
        if [ -n "$value" ]; then
            printf '%s' "$value"
            return
        fi
    done
    echo "zs_env: $key is not set (see .env.example)" >&2
    return 1
}
