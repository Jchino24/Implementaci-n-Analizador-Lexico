# Evidencias de ejecución

Cada archivo `.txt` de esta carpeta es la salida completa del compilador para un
programa de `casos_de_prueba/`. La salida incluye las tres fases:

1. **Léxica:** secuencia de tokens con lexema, tipo y línea.
2. **Sintáctica:** diagnóstico, AST (si la sintaxis es correcta) y errores con
   fragmento y caret.
3. **Semántica:** tabla de símbolos, firmas de funciones, diagnóstico con
   código `SEMxx`, línea, columna y sugerencia, y resultado final.

Archivos especiales:

| Archivo | Contenido |
|---|---|
| `resumen.txt` | Resultado de la suite completa: 63/63 casos aprobados. |
| `demostracion_fases.txt` | Vista consolidada de un caso válido, un error semántico y un error sintáctico. |

Convención de nombres:

- `valido_*.txt`: el programa debe terminar con código 0 y
  `RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE VÁLIDO`.
- `invalido_*.txt`: el programa debe terminar con código 1 y un veredicto de
  error.
- `invalido_semantico_*.txt`: el error es de la fase semántica.
- El resto de `invalido_*` corresponde a errores léxicos o sintácticos.

Para regenerar todas las evidencias:

```bash
./pruebas/ejecutar_pruebas.sh
```

```powershell
powershell -ExecutionPolicy Bypass -File .\pruebas\ejecutar_pruebas.ps1
```
