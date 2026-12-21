#!/bin/sh
# Espera a que GitHub termine la comprobación automática (.github/workflows/pages.yml) del último commit
# subido y dice si pasó. Si falla, dice en qué paso.
#   tools/ci.sh           espera (hasta 15 min) por el commit de HEAD
#   tools/ci.sh SHA       por otro commit
# Usa gh (GitHub CLI, con la sesión de EMRStuff) si está; en Windows vive en "C:\Program Files\GitHub CLI",
# fuera del PATH de Git Bash. Si no está, pregunta a GitHub con el permiso que git ya tiene guardado (Git
# Credential Manager), sin enseñarlo: así el límite es de 5000 consultas por hora en vez de 60.
set -eu
cd "$(dirname "$0")/.."
SHA=$(git rev-parse "${1:-HEAD}")
REPO=EMRStuff/fm1-moine
GH=$(command -v gh || true)
[ -z "$GH" ] && [ -x "/c/Program Files/GitHub CLI/gh.exe" ] && GH="/c/Program Files/GitHub CLI/gh.exe"
if [ -n "$GH" ] && "$GH" auth status >/dev/null 2>&1; then
    short=$(git rev-parse --short=7 "$SHA")
    i=0
    while :; do                                      # el run tarda unos segundos en aparecer tras el push
        id=$("$GH" run list -R "$REPO" --commit "$SHA" -L 1 --json databaseId -q '.[0].databaseId' 2>/dev/null || true)
        [ -n "$id" ] && break
        i=$((i + 1))
        if [ $i -gt 30 ]; then echo "GitHub no ha empezado la comprobación de $short"; exit 2; fi
        sleep 10
    done
    if "$GH" run watch -R "$REPO" "$id" --exit-status -i 15 >/dev/null 2>&1; then
        echo "comprobación de GitHub para $short: PASA"
        exit 0
    fi
    echo "comprobación de GitHub para $short: FALLA"
    "$GH" run view -R "$REPO" "$id" --log-failed 2>/dev/null | tail -20
    exit 1
fi
TOKEN=$(printf 'protocol=https\nhost=github.com\n\n' | GIT_TERMINAL_PROMPT=0 git credential fill 2>/dev/null |
    sed -n 's/^password=//p')
api() {
    if [ -n "$TOKEN" ]; then
        curl -s -H "Authorization: Bearer $TOKEN" "https://api.github.com/repos/$REPO/$1"
    else
        curl -s "https://api.github.com/repos/$REPO/$1"
    fi
}
PY=python3                                           # en Windows, "python3" puede ser el aviso de la Tienda
"$PY" -c "" 2>/dev/null || PY=python
i=0
while :; do
    out=$(api "actions/runs?head_sha=$SHA&per_page=1" | "$PY" -c '
import sys, json
d = json.load(sys.stdin)
if "workflow_runs" not in d:
    print("error", d.get("message", "?")); sys.exit()
r = d["workflow_runs"]
if not r:
    print("espera"); sys.exit()
r = r[0]
print(r["status"], r["conclusion"] or "-", r["id"], r["html_url"])')
    set -- $out
    case "$1" in
    error) echo "GitHub no contesta: $out"; exit 2 ;;
    completed) break ;;
    esac
    i=$((i + 1))
    if [ $i -gt 45 ]; then echo "tras 15 minutos aún no ha terminado ($out)"; exit 2; fi
    sleep 20
done
short=$(git rev-parse --short=7 "$SHA")
if [ "$2" = success ]; then
    echo "comprobación de GitHub para $short: PASA"
    exit 0
fi
echo "comprobación de GitHub para $short: FALLA ($2)  $4"
api "actions/runs/$3/jobs" | "$PY" -c '
import sys, json
for j in json.load(sys.stdin).get("jobs", []):
    for s in j.get("steps", []):
        if s.get("conclusion") == "failure":
            print("  falla el paso:", j["name"], "/", s["name"])'
exit 1
