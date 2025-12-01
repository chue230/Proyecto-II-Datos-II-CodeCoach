#!/usr/bin/env bash
set -Eeuo pipefail

# Args: SRC(.cpp) INPUT(.in) TIMEOUT_MS
if [[ $# -lt 3 ]]; then
  echo "[USAGE] $0 /work/main.cpp /work/case.in TIMEOUT_MS" >&2
  exit 1
fi

SRC="$1"
INPUT="$2"
TOUT_MS="$3"

BIN="/tmp/a.out"
COMP_ERR="/tmp/compile_err.txt"
RUN_OUT="/tmp/run_out.txt"
METRICS="/tmp/metrics.txt"

# Limpia archivos previos
rm -f "$BIN" "$COMP_ERR" "$RUN_OUT" "$METRICS"

# Compilar
if ! g++ -std=c++17 -O2 -pipe "$SRC" -o "$BIN" 2>"$COMP_ERR"; then
  echo "[COMPILE_ERROR]"
  cat "$COMP_ERR" || true
  exit 100
fi

sec=$(( (TOUT_MS + 999) / 1000 ))
if [[ $sec -le 0 ]]; then
  sec=1
fi

# Ejecutar midiendo tiempo y memoria
# - /usr/bin/time escribe métricas en $METRICS
# - stderr del programa sigue yendo a $COMP_ERR
if ! /usr/bin/time -f "CC_TIME_SEC=%e\nCC_MEM_KB=%M" -o "$METRICS" \
    timeout -k 1s "${sec}s" "$BIN" < "$INPUT" > "$RUN_OUT" 2>>"$COMP_ERR"; then

  code=$?
  if [[ $code -eq 124 ]]; then
    echo "[TIMEOUT]"
    cat "$COMP_ERR" || true
    # También imprimimos métricas si se generaron
    if [[ -f "$METRICS" ]]; then
      cat "$METRICS" 1>&2 || true
    fi
    exit 124
  else
    echo "[RUNTIME_ERROR]"
    cat "$COMP_ERR" || true
    if [[ -f "$METRICS" ]]; then
      cat "$METRICS" 1>&2 || true
    fi
    exit $code
  fi
fi

# OK: imprimir stdout del programa (sin métricas)
cat "$RUN_OUT"

# Enviar métricas por stderr para que el host las pueda parsear
if [[ -f "$METRICS" ]]; then
  cat "$METRICS" 1>&2
fi
