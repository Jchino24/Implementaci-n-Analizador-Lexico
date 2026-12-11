#!/usr/bin/env bash
#
# Compila el proyecto (si hace falta) y ejecuta todos los casos .lp.
# Los archivos cuyo nombre empieza por "valido_" deben terminar con código 0.
# Los archivos cuyo nombre empieza por "invalido_" deben terminar con código 1.
#
# Uso:
#   ./pruebas/ejecutar_pruebas.sh
#   ./pruebas/ejecutar_pruebas.sh --recompilar

set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 2
BUILD="$ROOT/build"
EVIDENCIAS="$ROOT/evidencias"
RESUMEN="$EVIDENCIAS/resumen.txt"

detectar_binario() {
    if [[ -x "$BUILD/analizador.exe" ]]; then
        BIN="$BUILD/analizador.exe"
    else
        BIN="$BUILD/analizador"
    fi
}

detectar_binario

if [[ "${1:-}" == "--recompilar" || ! -x "$BIN" ]]; then
    echo "== Compilando el proyecto =="
    if command -v cmake >/dev/null 2>&1; then
        cmake -S "$ROOT" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release || exit 2
        cmake --build "$BUILD" -j || exit 2
    elif command -v g++ >/dev/null 2>&1; then
        mkdir -p "$BUILD"
        g++ -std=c++17 -Wall -Wextra -O2 -o "$BUILD/analizador" src/*.cpp || exit 2
    else
        echo "ERROR: no se encontró cmake ni g++ para compilar." >&2
        exit 2
    fi
    detectar_binario
    echo
fi

mkdir -p "$EVIDENCIAS"
{
    echo "RESUMEN DE PRUEBAS - ANALIZADOR LP (ENTREGABLE 3)"
    echo "Generado por: pruebas/ejecutar_pruebas.sh"
    echo "Fecha: $(date '+%Y-%m-%d %H:%M:%S')"
    echo "======================================================================"
} > "$RESUMEN"

total=0
aprobadas=0
fallidas=0
validos=0
invalidos=0
invalidos_semanticos=0

shopt -s nullglob
archivos=("$ROOT"/casos_de_prueba/*.lp)
shopt -u nullglob

if [[ ${#archivos[@]} -eq 0 ]]; then
    echo "ERROR: no hay archivos .lp en casos_de_prueba/."
    exit 2
fi

echo "== Ejecutando casos de prueba =="
printf '%-8s %-46s %-10s %-10s\n' "ESTADO" "ARCHIVO" "ESPERADO" "OBTENIDO"
printf '%-8s %-46s %-10s %-10s\n' "------" "-------" "--------" "--------"

for archivo in "${archivos[@]}"; do
    nombre="$(basename "$archivo" .lp)"
    esperado=0
    if [[ "$nombre" == invalido_* ]]; then
        esperado=1
        invalidos=$((invalidos + 1))
        if [[ "$nombre" == invalido_semantico_* ]]; then
            invalidos_semanticos=$((invalidos_semanticos + 1))
        fi
    else
        validos=$((validos + 1))
    fi

    salida="$EVIDENCIAS/$nombre.txt"
    "$BIN" "casos_de_prueba/$nombre.lp" > "$salida" 2>&1
    obtenido=$?

    # Ademas del codigo de salida, se comprueba el veredicto impreso.
    veredicto_ok=1
    if [[ $esperado -eq 0 ]]; then
        grep -q "RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE VÁLIDO" "$salida" || veredicto_ok=0
    else
        grep -Eq "RESULTADO FINAL: PROGRAMA (CON ERRORES|SEMÁNTICAMENTE INVÁLIDO)" "$salida" || veredicto_ok=0
    fi

    total=$((total + 1))
    if [[ $obtenido -eq $esperado && $veredicto_ok -eq 1 ]]; then
        estado="OK"
        aprobadas=$((aprobadas + 1))
    else
        estado="FALLO"
        fallidas=$((fallidas + 1))
    fi

    printf '%-8s %-46s %-10s %-10s\n' "$estado" "$nombre.lp" "$esperado" "$obtenido"
    printf '%-8s %-46s esperado=%s obtenido=%s salida=evidencias/%s.txt\n' \
        "$estado" "$nombre.lp" "$esperado" "$obtenido" "$nombre" >> "$RESUMEN"

    if [[ $obtenido -ne $esperado ]]; then
        echo "  Últimas líneas de $salida:"
        tail -n 8 "$salida" | sed 's/^/    /'
    fi
done

{
    echo "======================================================================"
    echo "Total de casos:  $total"
    echo "Aprobados:       $aprobadas"
    echo "Fallidos:        $fallidas"
    echo "Válidos:         $validos"
    echo "Inválidos:       $invalidos"
    echo "  - semánticos:  $invalidos_semanticos"
    echo "  - léxicos/sintácticos: $((invalidos - invalidos_semanticos))"
    echo "Evidencias:      evidencias/"
    echo "======================================================================"
} | tee -a "$RESUMEN"

if [[ $fallidas -gt 0 ]]; then
    exit 1
fi
exit 0
